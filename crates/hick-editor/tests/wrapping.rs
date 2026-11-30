use hick_editor::wrapping::{
    Break, CodeWrapIndex, MeasuredBreak, Options, ProseParagraph, Strategy, WrapError, code_breaks,
    measure_prose_and_wrap, prose_breaks, wrap,
};

#[test]
fn ascii_code_index_preserves_candidate_offsets_and_source() {
    let source = "call(alpha, \"quoted, .method\", beta).next()\r\n  tail // ignored, .dot";
    let index = CodeWrapIndex::new(source.to_owned());
    let candidates = code_breaks(source);
    for offset in 0..=source.len() {
        let expected = candidates
            .iter()
            .rev()
            .find(|(point, _)| point.next <= offset);
        assert_eq!(
            index.window_end(offset),
            expected.map(|(point, _)| point.next)
        );
    }
    let rows = index
        .wrap_window(0..source.len(), policy(Strategy::Balanced, 24), |byte| {
            Some(byte as u32)
        })
        .unwrap();
    assert_eq!(rows.last().unwrap().next, source.len());
    let crlf = source.find("\r\n").unwrap() + 1;
    assert!(
        rows.iter()
            .all(|row| row.text.end != crlf && row.next != crlf)
    );
}

#[test]
fn multiline_code_index_keeps_hard_breaks_and_protected_continuations() {
    let source = concat!(
        "call(before, /* comment, .hidden\r\n",
        "nested, .hidden */ after, done);\r\n",
        "var raw = \"\"\"\r\n",
        "A 🐝, .hidden = \"quote\"\r\n",
        "\"\"\"; call(after, again); // skipped, .hidden\r\n",
        "call(last, wrapped);\r\n",
    );
    let options = Options {
        width: 20,
        continuation_indent: 3,
        strategy: Strategy::Balanced,
    };
    let index = CodeWrapIndex::new(source.into());
    let candidates = code_breaks(source);
    let inside = [
        "nested, .hidden",
        "A 🐝, .hidden = \"quote\"",
        "skipped, .hidden",
    ];
    for text in inside {
        let start = source.find(text).unwrap();
        assert!(candidates.iter().all(|(point, _)| point.mandatory
            || point.next <= start
            || point.end >= start + text.len()));
    }
    let hard_ends: Vec<_> = source.match_indices('\n').map(|(at, _)| at + 1).collect();
    assert_eq!(
        candidates
            .iter()
            .filter(|(point, _)| point.mandatory)
            .map(|(point, _)| point.next)
            .collect::<Vec<_>>(),
        hard_ends
    );
    let total = source.encode_utf16().count();
    let rows = index
        .wrap_window(0..total, options, |byte| Some(byte as u32))
        .unwrap();
    for &end in &hard_ends {
        let row = rows.iter().position(|row| row.next == end).unwrap();
        assert_eq!(&source[rows[row].text.end..end], "\r\n");
        assert_eq!(
            index.window_end(source[..end].encode_utf16().count()),
            Some(source[..end].encode_utf16().count())
        );
        if let Some(following) = rows.get(row + 1) {
            assert_eq!(following.text.start, end);
            assert_eq!(following.indent, 0);
        }
    }
    let start = source[..hard_ends[0]].encode_utf16().count();
    let end = source[..hard_ends[1]].encode_utf16().count();
    let resumed = index
        .wrap_window(start..end, options, |byte| Some(byte as u32))
        .unwrap();
    assert_eq!(resumed[0].indent, 0);
    assert_eq!(resumed.last().unwrap().next, hard_ends[1] - hard_ends[0]);
    assert!(
        rows.iter()
            .any(|row| row.indent == options.continuation_indent)
    );
}

#[test]
fn mixed_code_index_agrees_with_full_grapheme_segmentation() {
    use unicode_segmentation::UnicodeSegmentation;

    for source in [
        "send(a,\u{301}b, emoji👩‍💻, 🇳🇿, e\u{301}, café)\r\n",
        "call(before, \u{301}after, \u{600}.method(), 🐝)",
        r##"render(first, r#"see 🐝, é, \"# still", last)"##,
    ] {
        let mut boundaries: Vec<_> = source.grapheme_indices(true).map(|(at, _)| at).collect();
        boundaries.push(source.len());
        let expected: Vec<_> = code_breaks(source)
            .into_iter()
            .filter(|(point, _)| {
                boundaries.binary_search(&point.end).is_ok()
                    && boundaries.binary_search(&point.next).is_ok()
            })
            .map(|(point, _)| source[..point.next].encode_utf16().count())
            .collect();
        let index = CodeWrapIndex::new(source.to_owned());
        for offset in 0..=source.encode_utf16().count() {
            assert_eq!(
                index.window_end(offset),
                expected.iter().copied().rfind(|&at| at <= offset),
                "{source:?} at {offset}",
            );
        }
    }
}

#[test]
fn protected_code_runs_are_clipped_at_native_window_edges() {
    let source = "α,  \"🐝 one, two\",  tail\r\n";
    let units = |text: &str| source[..source.find(text).unwrap()].encode_utf16().count();
    let index = CodeWrapIndex::new(source.to_owned());
    let quote = units("\"🐝");
    let clip = units(" one")..units("two") + 2;
    let tail = units("tail");
    let length = source.encode_utf16().count();
    let visit = |range| {
        let mut runs = Vec::new();
        assert!(index.visit_runs(range, |run| {
            runs.push(run);
            true
        }));
        runs
    };
    assert_eq!(
        visit(0..length),
        vec![0..2, quote..tail - 2, tail..length - 2]
    );
    assert_eq!(visit(clip.clone()), vec![clip]);
    assert_eq!(visit(tail - 1..length - 3), vec![tail..length - 3]);
    assert!(!index.visit_runs(0..length, |_| false));
    assert!(!index.visit_runs(0..length + 1, |_| unreachable!()));
}

#[test]
fn code_windows_keep_quotes_and_comments_intact_and_reuse_continuation_indent() {
    let quote = "quoted, .method \\\" (x) ".repeat(60);
    let comment = "ignored, .other (x) ".repeat(60);
    let source = format!("  outer(first, \"{quote}\", /* {comment}*/ second(α,β), tail);");
    let utf16 = |byte| source[..byte].encode_utf16().count();
    let index = CodeWrapIndex::new(source.clone());
    for protected in [&quote, &comment] {
        let at = source.find(protected).unwrap();
        assert!(index.window_end(utf16(at + protected.len() / 2)).unwrap() < utf16(at));
    }

    let start = source.find("second").unwrap();
    let end = source.encode_utf16().count();
    let window = &source[start..];
    let options = Options {
        width: 12,
        continuation_indent: 3,
        strategy: Strategy::Balanced,
    };
    let rows = index
        .wrap_window(utf16(start)..end, options, |byte| {
            Some(window[..byte].chars().count() as u32)
        })
        .unwrap();
    assert!(rows.len() > 1);
    assert!(rows.iter().all(|row| row.indent == 3));
    assert_eq!(rows[0].text.start, 0);
    assert_eq!(rows.last().unwrap().next, window.len());
    assert!(
        index
            .wrap_window((utf16(start) + 1)..end, options, |_| Some(0))
            .is_none()
    );
}

#[test]
fn overflowing_word_wraps_at_graphemes_and_consumes_the_original_crlf() {
    let word = "e\u{301}".repeat(6);
    let piece = "e\u{301}e\u{301}";
    let source = format!("ok {word}\r\nfin");
    let measure = |byte| Some(source[..byte].chars().count() as u32);
    for strategy in [Strategy::FirstFit, Strategy::Balanced] {
        let rows = measure_prose_and_wrap(&source, policy(strategy, 5), measure).unwrap();
        let displayed: Vec<_> = rows.iter().map(|row| &source[row.text.clone()]).collect();
        assert_eq!(displayed, ["ok", piece, piece, piece, "fin"]);
        assert_eq!(&source[rows[3].text.end..rows[3].next], "\r\n");
        assert!(
            rows.windows(2)
                .all(|pair| pair[0].next == pair[1].text.start)
        );
    }
}

#[test]
fn overflow_keeps_an_indivisible_emoji_and_a_sparse_host_keeps_its_original_row() {
    let source = "👩‍💻";
    let measured = measure_prose_and_wrap(source, policy(Strategy::Balanced, 1), |byte| {
        (byte == source.len()).then_some(3)
    })
    .unwrap();
    assert_eq!(measured.len(), 1);
    assert_eq!(measured[0].text, 0..source.len());

    let source = "ordinary";
    let measured = measure_prose_and_wrap(source, policy(Strategy::Balanced, 2), |byte| {
        (byte == source.len()).then_some(source.len() as u32)
    })
    .unwrap();
    assert_eq!(measured.len(), 1);
    assert_eq!(measured[0].text, 0..source.len());
}

#[test]
fn recognizes_code_breaks_without_splitting_strings_or_comments() {
    let source = "  call(alpha, \"not, a break\", beta).map(next) // comment, still comment";
    let breaks = code_breaks(source);
    let quote = source.find('"').unwrap()..source.rfind('"').unwrap() + 1;
    let comment = source.find("//").unwrap();
    assert!(
        breaks
            .iter()
            .any(|(point, cost)| *cost == 0 && source[..point.end].ends_with("alpha,"))
    );
    assert!(
        breaks
            .iter()
            .any(|(point, cost)| *cost == 8 && source[point.next..].starts_with(".map"))
    );
    assert!(breaks.iter().all(
        |(point, _)| point.mandatory || (!quote.contains(&point.end) && point.next <= comment)
    ));
}

#[test]
fn direct_and_indexed_code_wrap_share_grapheme_boundaries() {
    use unicode_segmentation::UnicodeSegmentation;

    let source = "call(first,\u{301}next, second \u{301}value, last) \u{600}   ";
    let interior = [
        source.find(",\u{301}").unwrap() + 1,
        source.find(" \u{301}").unwrap() + 1,
        source.len() - 3,
    ];
    let mut graphemes: Vec<_> = source
        .grapheme_indices(true)
        .map(|(byte, _)| byte)
        .collect();
    graphemes.push(source.len());
    for byte in interior {
        assert!(
            !graphemes.contains(&byte),
            "fixture offset {byte} is a grapheme boundary"
        );
    }
    let breaks = code_breaks(source);
    assert!(
        breaks
            .iter()
            .all(|(point, _)| graphemes.contains(&point.end) && graphemes.contains(&point.next))
    );
    assert_eq!(breaks.last().unwrap().0.next, source.len());
    assert_eq!(breaks.last().unwrap().0.end, source.len() - 2);
    assert!(
        breaks
            .iter()
            .any(|(point, _)| !point.mandatory && source[..point.end].ends_with("next,"))
    );

    let index = CodeWrapIndex::new(source.to_owned());
    let units = source.encode_utf16().count();
    assert_eq!(index.window_end(units), Some(units));
    let options = policy(Strategy::Balanced, 16);
    let advance = |offset| {
        graphemes
            .binary_search(&offset)
            .ok()
            .map(|width| width as u32)
    };
    let measured: Vec<_> = breaks
        .into_iter()
        .map(|(location, _)| MeasuredBreak {
            location,
            end_width: advance(location.end).unwrap(),
            next_width: advance(location.next).unwrap(),
            penalty: 0,
        })
        .collect();
    let direct = wrap(source, &measured, options).unwrap();
    let indexed = index.wrap_window(0..units, options, advance).unwrap();
    assert!(direct.len() > 1 && indexed.len() > 1);
    for row in direct.iter().chain(&indexed) {
        assert!(graphemes.contains(&row.text.start) && graphemes.contains(&row.text.end));
    }
}

#[test]
fn preserves_rust_hash_delimited_literals_in_direct_and_indexed_wrapping() {
    for literal in [
        r###"r##"quote "#, fake(a,b).chain and 🐝"##"###,
        r##"br#"byte "quote", fake(a,b)"#"##,
        r##"cr#"C "quote", fake(a,b)"#"##,
    ] {
        let prefix = "send(before,";
        let source = format!("{prefix}{literal},after)");
        let following = prefix.len() + literal.len() + 1;
        let candidates: Vec<_> = code_breaks(&source)
            .into_iter()
            .filter_map(|(point, _)| (!point.mandatory).then_some(point.next))
            .collect();
        assert_eq!(candidates, [prefix.len(), following]);
        let index = CodeWrapIndex::new(source.clone());
        let utf16 = |byte| source[..byte].encode_utf16().count();
        assert_eq!(index.window_end(utf16(following - 2)), Some(prefix.len()));
        assert_eq!(index.window_end(utf16(following)), Some(utf16(following)));
        let rows = index
            .wrap_window(
                0..utf16(source.len()),
                policy(Strategy::Balanced, 16),
                |byte| Some(source[..byte].chars().count() as u32),
            )
            .unwrap();
        assert!(
            rows.iter()
                .any(|row| source[row.text.clone()].contains(literal))
        );
    }

    let typing = r###"send(first,r##"quote "#, fake(a,b).chain"###;
    let candidates = code_breaks(typing);
    assert_eq!(candidates.len(), 2);
    assert_eq!(candidates[0].0.next, "send(first,".len());
    assert!(candidates[1].0.mandatory);
}
#[test]
fn csharp_literals_keep_internal_tokens_intact_and_resume_at_separators() {
    for literal in [
        r#"@"C:\temp\""#,
        r#"@"C:\prefix\""quoted, .member"" 🐝 text""#,
        r#"$@"path {name}\ trailing ""quoted, .member"" ""#,
        r#"@$"path {name}\ trailing ""quoted, .member"" ""#,
        r#""""quoted "part, .member" // literal \""""#,
        r#"""""nested """part, .member""" // literal \"""""#,
    ] {
        let prefix = "send(head, ";
        let source = format!("{prefix}{literal}, after).tail()");
        let start = prefix.len();
        let end = start + literal.len();
        let points = code_breaks(&source);
        assert!(
            points
                .iter()
                .all(|(point, _)| { point.mandatory || point.next <= start || point.end >= end }),
            "break inside {literal}"
        );
        assert!(
            points
                .iter()
                .any(|(point, cost)| *cost == 0 && point.end == end + 1),
            "did not resume after {literal}"
        );
        assert!(
            points
                .iter()
                .any(|(point, cost)| { *cost == 8 && source[point.next..].starts_with(".tail") })
        );
        let index = CodeWrapIndex::new(source.clone());
        let before_end = source[..end].encode_utf16().count() - 1;
        assert_eq!(
            index.window_end(before_end),
            Some(prefix.encode_utf16().count())
        );
    }
}

#[test]
fn csharp_interpolations_keep_nested_expression_quotes_intact() {
    for literal in [
        r#"$"Result {Render("inner, .member", "}")} tail""#,
        r#"$@"Result {Render("inner, .member", "}")} tail""#,
        r#"@$"{{literal}} {(name == "x, .member" ? "yes" : "no")} tail""#,
        r#"$"Value {Render($@"Nested {Render("inner, .member", "}")}", "")} tail""#,
        r#"$@"Value {new { Label = "}" }.Label /* comment } , .member */} tail""#,
        r#"$@"Value {(global::System.Char.ToString('}')),8} {42:00.00} tail""#,
        r#"$"Value {Render("""nested "inner, .member" """, "")} tail""#,
        r#"$"""Value {Render("""inner, .member and }""", "")} end""""#,
        r#"$$"""literal {", .member"} {{{Render("inner, .member", "}")}}} end""""#,
        r#"$$""""literal """ triple quote {{Render("inner, .member", "}")}} end"""""#,
        r#"$$"""Value {{42,8:00.00}} and {{new { Label = "}" }.Label}} end""""#,
        r#"$"""Value {Render($$"""inner {{Render("nested, .member", "}")}}""", "")} end""""#,
    ] {
        let prefix = "send(head, ";
        let source = format!("{prefix}{literal}, after).tail()");
        let start = prefix.len();
        let end = start + literal.len();
        let points = code_breaks(&source);
        assert!(
            points
                .iter()
                .all(|(point, _)| { point.mandatory || point.next <= start || point.end >= end }),
            "break inside {literal}"
        );
        assert!(
            points
                .iter()
                .any(|(point, cost)| *cost == 0 && point.end == end + 1),
            "did not resume after {literal}"
        );
        let index = CodeWrapIndex::new(source.clone());
        let through_literal = source[..end].encode_utf16().count();
        assert_eq!(
            index.window_end(through_literal - 1),
            Some(prefix.encode_utf16().count())
        );
    }
}

#[test]
fn csharp_unfinished_interpolation_keeps_its_nested_expression_closed_to_wrapping() {
    let prefix = "send(head, ";
    for literal in [
        r#"$@"{Render("inner, .member", "") + another, more"#,
        r#"$"Open {Render("has a }", "") // comment, ) .member"#,
        r#"$$"""Open {{Render("""inner, .member""", "") + another, more"#,
        r#"$$"""Open {{42:00.00} still, .format"#,
    ] {
        let source = format!("{prefix}{literal}");
        assert!(
            code_breaks(&source)
                .iter()
                .all(|(point, _)| point.mandatory || point.next <= prefix.len())
        );
    }
}

#[test]
fn empty_triple_quote_keeps_following_separators() {
    let literal = "\"".repeat(6);
    let source = format!("call(head, {literal}, after).tail()");
    let points = code_breaks(&source);
    assert!(
        points
            .iter()
            .any(|(point, _)| source[point.next..].starts_with("after"))
    );
}

#[test]
fn csharp_unfinished_verbatim_and_raw_literals_have_no_internal_breaks() {
    let prefix = "send(head, ";
    for literal in [
        r#"@"C:\temp\ \""Unfinished, .member"#,
        r#""""unfinished "part, .member" // still literal"#,
    ] {
        let source = format!("{prefix}{literal}");
        let points = code_breaks(&source);
        assert!(
            points
                .iter()
                .all(|(point, _)| point.mandatory || point.next <= prefix.len())
        );
        assert!(points.iter().any(|(point, _)| point.next == prefix.len()));
    }
}

#[test]
fn prefers_outer_arguments_and_resumes_after_inline_block_comments() {
    let source = "send(first, combine(α,β), /* ,, { ( */ tail, last)";
    let candidates = code_breaks(source);
    let cost_after = |suffix: &str| {
        candidates
            .iter()
            .find(|(point, _)| source[..point.end].ends_with(suffix))
            .map(|(_, cost)| *cost)
    };
    assert_eq!(cost_after("first,"), Some(0));
    assert_eq!(cost_after("α,"), Some(24));
    assert_eq!(cost_after("β),"), Some(0));
    assert_eq!(cost_after("tail,"), Some(0));
    let comment = source.find("/*").unwrap()..source.find("*/").unwrap() + 2;
    assert!(
        candidates
            .iter()
            .all(|(point, _)| !comment.contains(&point.end))
    );

    let source = "send(first, /* α, β";
    let comment = source.find("/*").unwrap();
    assert!(
        code_breaks(source)
            .iter()
            .all(|(point, _)| point.mandatory || point.end < comment)
    );
}

#[test]
fn keeps_a_nested_call_together_when_it_fits_on_the_continuation() {
    let source = "send(first_thing, combine(aa, bb), last)";
    let options = Options {
        continuation_indent: 2,
        ..policy(Strategy::Balanced, 29)
    };
    let rows = |use_costs| {
        let candidates = code_breaks(source)
            .into_iter()
            .map(|(location, weight)| MeasuredBreak {
                end_width: location.end as u32,
                next_width: location.next as u32,
                penalty: if use_costs {
                    options.width.pow(2) * weight / 100
                } else {
                    0
                },
                location,
            })
            .collect::<Vec<_>>();
        wrap(source, &candidates, options)
            .unwrap()
            .into_iter()
            .map(|row| &source[row.text])
            .collect::<Vec<_>>()
    };
    assert_eq!(rows(false), ["send(first_thing, combine(aa,", "bb), last)"]);
    assert_eq!(rows(true), ["send(first_thing,", "combine(aa, bb), last)"]);
}

fn measured(source: &str) -> Vec<MeasuredBreak> {
    prose_breaks(source)
        .filter(|point| point.next != 0)
        .map(|location| MeasuredBreak {
            end_width: source[..location.end].chars().count() as u32,
            next_width: source[..location.next].chars().count() as u32,
            location,
            penalty: 0,
        })
        .collect()
}

fn policy(strategy: Strategy, width: u32) -> Options {
    Options {
        width,
        continuation_indent: 0,
        strategy,
    }
}

#[test]
fn balances_intermediate_prose_rows() {
    let source = "aa bb cc dddd eeeeee";
    let candidates = measured(source);
    let lines = |strategy| {
        wrap(source, &candidates, policy(strategy, 10))
            .unwrap()
            .into_iter()
            .map(|row| &source[row.text])
            .collect::<Vec<_>>()
    };
    assert_eq!(lines(Strategy::FirstFit), ["aa bb cc", "dddd", "eeeeee"]);
    assert_eq!(lines(Strategy::Balanced), ["aa bb", "cc dddd", "eeeeee"]);
}

#[test]
fn balanced_layout_can_span_dense_rows_after_a_hard_break() {
    let source = format!("題\n{}", "語".repeat(300));
    let candidates = measured(&source);
    let options = Options {
        continuation_indent: 2,
        ..policy(Strategy::Balanced, 200)
    };
    let rows = wrap(&source, &candidates, options).unwrap();
    assert_eq!(
        rows.iter()
            .map(|row| (source[row.text.clone()].chars().count(), row.indent))
            .collect::<Vec<_>>(),
        [(1, 0), (198, 2), (102, 2)]
    );
    assert_eq!(rows[0].next, "題\n".len());
    assert_eq!(rows.last().unwrap().next, source.len());
}

#[test]
fn dense_rows_choose_a_break_beyond_the_old_lookback_when_first_fit_is_costly() {
    let source = "語".repeat(300);
    let mut breaks = measured(&source);
    breaks[199].penalty = 5_000;
    let rows = wrap(&source, &breaks, policy(Strategy::Balanced, 200)).unwrap();
    assert_eq!(
        rows.into_iter().map(|row| row.next).collect::<Vec<_>>(),
        [199 * "語".len(), source.len()]
    );
}

#[test]
fn exact_balancing_matches_exhaustive_search_with_penalties_and_equal_advances() {
    let mut seed = 0x982f_3b1du32;
    let mut sample = |bound| {
        seed = seed.wrapping_mul(1664525).wrapping_add(1013904223);
        (seed >> 8) % bound
    };
    for trial in 0..200 {
        let dense = trial % 5 == 0;
        let size = if dense { 400 } else { 12 + trial };
        let source = "a ".repeat(size);
        let width = 1 + sample(if dense { 500 } else { 120 });
        let indent = sample(if dense { width.min(6) } else { width });
        let mut advance = 0;
        let breaks = (0..size)
            .map(|index| {
                let end_width = advance + sample(if dense { 3 } else { 10 });
                advance = end_width + sample(3);
                MeasuredBreak {
                    location: Break {
                        end: index * 2 + 1,
                        next: index * 2 + 2,
                        mandatory: index + 1 == size,
                    },
                    end_width,
                    next_width: advance,
                    penalty: sample(50),
                }
            })
            .collect::<Vec<_>>();

        let mut best = vec![(0u128, 0usize)];
        for to in 1..=size {
            let mut winner = (u128::MAX, to - 1);
            for from in 0..to {
                let room = if from == 0 { width } else { width - indent };
                let start = if from == 0 {
                    0
                } else {
                    breaks[from - 1].next_width
                };
                let used = breaks[to - 1].end_width - start;
                if used > room && to - from > 1 {
                    continue;
                }
                let slack = u128::from(room.abs_diff(used));
                let charge = if to == size {
                    if used > room { slack * slack } else { 0 }
                } else {
                    slack * slack + u128::from(breaks[to - 1].penalty)
                };
                winner = winner.min((best[from].0 + charge, from));
            }
            best.push(winner);
        }
        let mut expected = Vec::new();
        let mut cursor = size;
        while cursor > 0 {
            expected.push(breaks[cursor - 1].location.next);
            cursor = best[cursor].1;
        }
        expected.reverse();
        let actual = wrap(
            &source,
            &breaks,
            Options {
                width,
                continuation_indent: indent,
                strategy: Strategy::Balanced,
            },
        )
        .unwrap()
        .into_iter()
        .map(|row| row.next)
        .collect::<Vec<_>>();
        assert_eq!(
            actual, expected,
            "trial {trial}, width {width}, indent {indent}"
        );
    }
}
#[test]
fn supports_syntax_penalties_and_visual_continuation_indent() {
    let code = "call(alpha, beta + gamma)";
    let candidates =
        [(11, 12, 0), (18, 19, 200), (25, 25, 0)].map(|(end, next, penalty)| MeasuredBreak {
            location: Break {
                end,
                next,
                mandatory: next == code.len(),
            },
            end_width: end as u32,
            next_width: next as u32,
            penalty,
        });
    let lines = wrap(
        code,
        &candidates,
        Options {
            width: 20,
            continuation_indent: 2,
            strategy: Strategy::Balanced,
        },
    )
    .unwrap();
    assert_eq!(lines.len(), 2);
    assert_eq!(
        (&code[lines[0].text.clone()], lines[0].indent),
        ("call(alpha,", 0)
    );
    assert_eq!(
        (&code[lines[1].text.clone()], lines[1].indent),
        ("beta + gamma)", 2)
    );
}

#[test]
fn prose_trims_only_complete_whitespace_graphemes() {
    use unicode_segmentation::UnicodeSegmentation;

    let source = "alpha \u{600}   \r\nnext \u{600} ";
    let mut boundaries: Vec<_> = source
        .grapheme_indices(true)
        .map(|(byte, _)| byte)
        .collect();
    boundaries.push(source.len());
    let advance = |byte| {
        boundaries
            .binary_search(&byte)
            .ok()
            .map(|width| width as u32)
    };
    let lines = measure_prose_and_wrap(source, policy(Strategy::Balanced, 12), advance).unwrap();
    assert_eq!(lines.len(), 2);
    assert_eq!(&source[lines[0].text.clone()], "alpha \u{600} ");
    assert_eq!(&source[lines[0].text.end..lines[0].next], "  \r\n");
    assert_eq!(lines[1].text.start, lines[0].next);
    assert_eq!(&source[lines[1].text.clone()], "next \u{600} ");
    assert_eq!(lines[1].next, source.len());
}

#[test]
fn preserves_unicode_breaks_and_indivisible_items() {
    let source = "é🐝\r\n\r\nlong_identifier\r\n終";
    let lines = wrap(source, &measured(source), policy(Strategy::Balanced, 3)).unwrap();
    assert_eq!(
        lines
            .iter()
            .map(|line| &source[line.text.clone()])
            .collect::<Vec<_>>(),
        ["é🐝", "", "long_identifier", "終"]
    );
    let mut byte = 0;
    for line in lines {
        assert_eq!(line.text.start, byte);
        byte = line.next;
    }
    assert_eq!(byte, source.len());
    assert_eq!(
        wrap("", &[], policy(Strategy::FirstFit, 10)).unwrap()[0].text,
        0..0
    );
}

#[test]
fn rejects_offsets_inside_a_scalar_and_hidden_non_whitespace() {
    let mut bad = measured("🐝!");
    bad[0].location.end = 1;
    assert_eq!(
        wrap("🐝!", &bad, policy(Strategy::Balanced, 5)),
        Err(WrapError::InvalidBreaks)
    );
    let mut bad = measured("abc");
    bad[0].location.end = 1;
    assert_eq!(
        wrap("abc", &bad, policy(Strategy::Balanced, 5)),
        Err(WrapError::InvalidBreaks)
    );
}

#[test]
fn preserves_the_extra_width_of_the_first_row() {
    let source = "aa bb cc dd";
    let result = wrap(
        source,
        &measured(source),
        Options {
            width: 8,
            continuation_indent: 4,
            strategy: Strategy::Balanced,
        },
    )
    .unwrap();
    assert_eq!(&source[result[0].text.clone()], "aa bb cc");
    assert_eq!(&source[result[1].text.clone()], "dd");
}
#[test]
fn balances_a_paragraph_across_its_authored_lines() {
    let source = "aa bb cc\r\ndddd eeeeee\r\nnext line";
    let paragraph = ProseParagraph::new(source, &[8]).unwrap();
    let text = paragraph.text();
    assert_eq!(text, "aa bb cc dddd eeeeee\r\nnext line");
    let candidates = measured(text);
    let rows = wrap(text, &candidates, policy(Strategy::Balanced, 10)).unwrap();
    assert_eq!(
        rows.iter()
            .map(|row| &text[row.text.clone()])
            .collect::<Vec<_>>(),
        ["aa bb", "cc dddd", "eeeeee", "next line"],
    );
    let row = &rows[1];
    let start = paragraph.source_offset(row.text.start).unwrap();
    let end = paragraph.source_offset(row.text.end).unwrap();
    assert_eq!(&source[start..end], "cc\r\ndddd");
    let mut consumed = 0;
    for row in rows {
        assert_eq!(paragraph.source_offset(row.text.start), Some(consumed));
        consumed = paragraph.source_offset(row.next).unwrap();
    }
    assert_eq!(consumed, source.len());
}

#[test]
fn maps_soft_endings_and_unicode_boundaries_in_both_directions() {
    let source = "é\r\n🐝\n終\rλ\r\n!";
    let paragraph = ProseParagraph::new(source, &[2, 8, 12, 15]).unwrap();
    assert_eq!(paragraph.text(), "é 🐝 終 λ !");
    for offset in 0..=source.len() {
        if source.is_char_boundary(offset) && ![3, 16].contains(&offset) {
            let display = paragraph.display_offset(offset).unwrap();
            assert_eq!(paragraph.source_offset(display), Some(offset));
        } else {
            assert_eq!(paragraph.display_offset(offset), None);
        }
    }
    assert_eq!(paragraph.display_offset(source.len() + 1), None);
    assert_eq!(paragraph.source_offset(1), None);
    assert_eq!(paragraph.source_offset(paragraph.text().len() + 1), None);
    for invalid in [&[3][..], &[1], &[2, 2], &[8, 2], &[usize::MAX]] {
        assert!(ProseParagraph::new(source, invalid).is_err());
    }
}
