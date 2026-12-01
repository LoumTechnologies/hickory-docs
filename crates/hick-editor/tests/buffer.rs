use hick_editor::{Buffer, Change, EditError, Snapshot};

fn read(snapshot: &Snapshot, bytes: std::ops::Range<usize>) -> String {
    snapshot.chunks(bytes).unwrap().collect()
}

#[test]
fn direct_change_ranges_reconstruct_every_scalar_aligned_replacement() {
    for source in ["", "a", "α🐝\r\nend", "e\u{301}\0\rX\n"] {
        let boundaries: Vec<_> = source.char_indices().map(|(at, _)| at)
            .chain(std::iter::once(source.len())).collect();
        for &start in &boundaries {
            for &end in boundaries.iter().filter(|&&at| at >= start) {
                for replacement in ["", "x", "👝e\u{301}", "\r\n", "\0"] {
                    let mut buffer = Buffer::new(source);
                    let before = buffer.snapshot();
                    buffer.replace(&before, start..end, replacement).unwrap();
                    let after = buffer.snapshot();
                    if start == end && replacement.is_empty() {
                        assert!(after.same_revision(&before));
                        continue;
                    }
                    let change = after.change_from(&before).unwrap();
                    let rebuilt = format!("{}{}{}", read(&before, 0..change.before.start),
                        read(&after, change.after.clone()), read(&before, change.before.end..before.len_bytes()));
                    assert_eq!(rebuilt, read(&after, 0..after.len_bytes()));
                    assert_eq!(change.before, start..end);
                    assert_eq!(read(&after, change.after.clone()), replacement);
                    let inverse = Change { before: change.after.clone(), after: change.before.clone() };
                    for _ in 0..3 {
                        let current = buffer.snapshot();
                        buffer.restore(&current, &before).unwrap();
                        let undone = buffer.snapshot();
                        assert_eq!(undone.change_from(&current), Some(&inverse));
                        assert!(!undone.same_revision(&before));
                        assert!(undone.same_text(&before));
                        buffer.restore(&undone, &after).unwrap();
                        let redone = buffer.snapshot();
                        assert_eq!(redone.change_from(&undone), Some(change));
                        assert!(redone.same_text(&after));
                        assert!(!redone.same_revision(&after));
                    }
                }
            }
        }
    }
}

#[test]
fn direct_change_restore_receipts_follow_adjacent_history_without_reactivating_revisions() {
    let mut buffer = Buffer::new("α🐝\r\n");
    let a = buffer.snapshot();
    buffer.replace(&a, 2..6, "x").unwrap();
    let b = buffer.snapshot();
    buffer.replace(&b, 0..2, "e\u{301}").unwrap();
    let c = buffer.snapshot();
    for saved in [&b, &a, &b, &c, &b, &a] {
        let previous = buffer.snapshot();
        buffer.restore(&previous, saved).unwrap();
        let current = buffer.snapshot();
        let change = current.change_from(&previous).unwrap();
        assert_eq!(format!("{}{}{}", read(&previous, 0..change.before.start),
            read(&current, change.after.clone()), read(&previous, change.before.end..previous.len_bytes())),
            read(saved, 0..saved.len_bytes()));
        assert!(!current.same_revision(saved));
        assert_eq!(buffer.replace(&previous, 0..0, "stale"), Err(EditError::StaleSnapshot));
    }
    let previous = buffer.snapshot();
    buffer.restore(&previous, &c).unwrap(); // Skip B: no arbitrary-history search.
    assert!(buffer.snapshot().change_from(&previous).is_none());
    let previous = buffer.snapshot();
    buffer.restore(&previous, &c).unwrap(); // Known same text, fresh source revision.
    let same = buffer.snapshot();
    assert_eq!(same.change_from(&previous), Some(&Change { before: 0..0, after: 0..0 }));
    assert!(!same.same_revision(&previous));
    let unrelated = Buffer::new(&read(&same, 0..same.len_bytes())).snapshot();
    buffer.restore(&same, &unrelated).unwrap();
    assert!(buffer.snapshot().change_from(&same).is_none());
    let base = buffer.snapshot();
    buffer.replace_many(&base, [(0..0, "start"), (base.len_bytes()..base.len_bytes(), "end")]).unwrap();
    let batch = buffer.snapshot();
    buffer.restore(&batch, &base).unwrap();
    assert!(buffer.snapshot().change_from(&batch).is_none());
}

#[test]
fn direct_change_receipts_require_the_exact_predecessor() {
    let mut buffer = Buffer::new("α🐝\r\nend");
    let base = buffer.snapshot();
    let equal = Buffer::new("α🐝\r\nend").snapshot();
    assert!(base.change_from(&base).is_none());
    assert!(buffer.replace(&base, 3..6, "x").is_err());
    assert!(buffer.snapshot().same_revision(&base));
    let ranges = buffer.replace(&base, 2..6, "👝e\u{301}").unwrap();
    let edited = buffer.snapshot();
    assert_eq!(edited.change_from(&base), Some(&ranges));
    assert_eq!(edited.change_from(&base.clone()), Some(&ranges));
    assert!(edited.change_from(&equal).is_none());
    assert!(edited.change_from(&edited).is_none());
    let change = edited.change_from(&base).unwrap();
    assert_eq!(read(&base, change.before.clone()), "🐝");
    assert_eq!(read(&edited, change.after.clone()), "👝e\u{301}");
    buffer.replace(&edited, edited.len_bytes()..edited.len_bytes(), "!").unwrap();
    let next = buffer.snapshot();
    assert!(next.change_from(&base).is_none());
    assert!(next.change_from(&edited).is_some());
    buffer.restore(&next, &edited).unwrap();
    let restored = buffer.snapshot();
    assert!(restored.same_text(&edited));
    assert!(restored.change_from(&edited).is_none());
    assert_eq!(restored.change_from(&next), Some(&Change { before: edited.len_bytes()..next.len_bytes(), after: edited.len_bytes()..edited.len_bytes() }));
    buffer.replace_many(&restored, [(0..2, "a"), (restored.len_bytes()..restored.len_bytes(), "!")]).unwrap();
    assert!(buffer.snapshot().change_from(&restored).is_none());
}

#[test]
fn direct_change_receipts_cover_empty_deletion_and_identical_replacement() {
    let mut buffer = Buffer::new("x\r\n🐝");
    let base = buffer.snapshot();
    buffer.replace(&base, 0..0, "").unwrap();
    assert!(buffer.snapshot().same_revision(&base));
    let identical = buffer.replace(&base, 3..7, "🐝").unwrap();
    let same = buffer.snapshot();
    assert!(same.same_text(&base));
    assert!(!same.same_revision(&base));
    assert_eq!(same.change_from(&base), Some(&identical));
    let deletion = buffer.replace(&same, 0..same.len_bytes(), "").unwrap();
    let empty = buffer.snapshot();
    assert_eq!(empty.change_from(&same), Some(&deletion));
    assert_eq!(deletion.after, 0..0);
    let insertion = buffer.replace(&empty, 0..0, "🐝\r\n").unwrap();
    assert_eq!(buffer.snapshot().change_from(&empty), Some(&insertion));
}

#[test]
fn restored_text_does_not_reactivate_old_revisions() {
    let mut buffer = Buffer::new("😀\r\n");
    let original = buffer.snapshot();
    buffer.replace(&original, 0..4, "abc").unwrap();
    let edited = buffer.snapshot();
    assert_eq!(
        buffer.restore(&original, &original),
        Err(EditError::StaleSnapshot)
    );
    buffer.restore(&edited, &original).unwrap();
    let restored = buffer.snapshot();
    assert!(restored.same_text(&original));
    assert!(!restored.same_revision(&original));
    assert_eq!(
        buffer.replace(&original, 0..4, "stale"),
        Err(EditError::StaleSnapshot)
    );
    assert_eq!(buffer.restore(&edited, &edited), Err(EditError::StaleSnapshot));
    buffer.restore(&restored, &edited).unwrap();
    assert!(buffer.snapshot().same_text(&edited));
}

#[test]
fn source_and_host_offsets_agree_on_unicode_boundaries() {
    let buffer = Buffer::new("a😀e\u{301}\r\nsecond\n");
    let source = buffer.snapshot();

    assert_eq!(source.byte_to_utf16(5), Some(3));
    assert_eq!(source.utf16_to_byte(3), Some(5));
    assert_eq!(source.utf16_to_byte(2), None);
    assert_eq!(source.byte_to_utf16(3), None);
    assert_eq!(
        source.utf16_to_byte(source.len_utf16()),
        Some(source.len_bytes())
    );
    assert!(source.chunks(2..5).is_none());
    assert_eq!(source.line_count(), 3);
    assert_eq!(
        read(&source, source.line_bytes(0..1).unwrap()),
        "a😀e\u{301}\r\n"
    );
    assert_eq!(read(&source, source.line_bytes(1..3).unwrap()), "second\n");
    assert_eq!(
        source.line_bytes(3..3),
        Some(source.len_bytes()..source.len_bytes())
    );
    assert_eq!(source.line_bytes(3..4), None);
}

#[test]
fn edits_are_atomic_and_scoped_to_their_snapshot() {
    let mut buffer = Buffer::new("a😀z");
    let original = buffer.snapshot();
    let same_text_elsewhere = Buffer::new("a😀z").snapshot();

    assert_eq!(
        buffer.replace(&original, 1..3, ""),
        Err(EditError::InvalidRange)
    );
    assert!(buffer.is_current(&original));
    assert_eq!(
        buffer.replace(&same_text_elsewhere, 1..5, ""),
        Err(EditError::StaleSnapshot),
    );
    assert_eq!(
        buffer.replace(&original, 1..5, "é"),
        Ok(Change {
            before: 1..5,
            after: 1..3
        }),
    );
    let edited = buffer.snapshot();
    assert_eq!(read(&original, 0..original.len_bytes()), "a😀z");
    assert_eq!(read(&edited, 0..edited.len_bytes()), "aéz");
    assert_eq!(
        buffer.replace(&original, 1..5, ""),
        Err(EditError::StaleSnapshot)
    );
    assert!(buffer.is_current(&edited));
}

#[test]
fn exact_literal_search_reports_scalar_ranges_and_can_stop() {
    let prefix = "x".repeat(6_000);
    let source = Buffer::new(&format!("{prefix}🐝a\r\n🐝a\r\naaaaa")).snapshot();
    let from = prefix.len();
    let mut ranges = Vec::new();
    assert_eq!(source.visit_literal_matches_utf16(1..source.len_utf16(), "🐝a\r\n", |range| {
        ranges.push(range);
        true
    }), Some(()));
    assert_eq!(ranges, [from..from + 5, from + 5..from + 10]);
    assert_eq!(source.visit_literal_matches_utf16(from + 1..source.len_utf16(), "a", |_| true), None);
    assert_eq!(source.visit_literal_matches_utf16(0..source.len_utf16(), "", |_| true), None);
    let mut overlapping = Vec::new();
    assert_eq!(source.visit_literal_matches_utf16(from + 10..source.len_utf16(), "aa", |range| {
        overlapping.push(range);
        overlapping.len() < 2
    }), Some(()));
    assert_eq!(overlapping, [from + 10..from + 12, from + 12..from + 14]);
    let mut visited = 0;
    source.visit_literal_matches_utf16(from + 10..source.len_utf16(), "a", |_| {
        visited += 1;
        false
    }).unwrap();
    assert_eq!(visited, 1);
}

#[test]
fn exact_literal_search_stitches_large_unicode_ranges() {
    let source = Buffer::new(&"é🐝\r\n".repeat(48_001)).snapshot();
    let mut matches = 0;
    source
        .visit_literal_matches_utf16(5..source.len_utf16(), "é🐝\r\né🐝", |range| {
            let start = 5 + matches * 10;
            assert_eq!(range, start..start + 8);
            matches += 1;
            true
        })
        .unwrap();
    assert_eq!(matches, 24_000);
}

#[test]
fn exact_literal_search_accepts_queries_larger_than_a_window() {
    let query = "🐝".repeat(40_000) + "é";
    let text = "α".repeat(90_001) + &query + "\r\n" + &query;
    let source = Buffer::new(&text).snapshot();
    let width = query.encode_utf16().count();
    let mut matches = Vec::new();
    source
        .visit_literal_matches_utf16(1..source.len_utf16(), &query, |range| {
            matches.push(range);
            true
        })
        .unwrap();
    let start = 90_001;
    assert_eq!(
        matches,
        [start..start + width, start + width + 2..start + 2 * width + 2]
    );
}

#[test]
fn equality_remains_exact_after_editing_a_distant_chunk() {
    let body = "row 🐝\r\n".repeat(1000);
    let original = format!("A{body}é");
    let mut buffer = Buffer::new(&original);
    let base = buffer.snapshot();
    let tail = original.len() - "é".len()..original.len();
    buffer.replace_many(&base, [(tail.clone(), "ab")]).unwrap();
    let edited = buffer.snapshot();

    assert!(!edited.matches_bytes(original.as_bytes()));
    assert!(!edited.same_text(&base));
    assert!(!base.same_text(&edited));

    let independently_changed = format!("B{body}ab");
    assert!(!edited.matches_bytes(independently_changed.as_bytes()));
    assert!(!edited.same_text(&Buffer::new(&independently_changed).snapshot()));

    buffer.replace(&edited, tail, "é").unwrap();
    let restored = buffer.snapshot();
    assert!(restored.matches_bytes(original.as_bytes()));
    assert!(restored.same_text(&base));
    assert!(!restored.same_revision(&base));

    let split = original.find('🐝').unwrap();
    let mut rejoined = Buffer::new("");
    for part in [&original[..split], &original[split..]] {
        let current = rejoined.snapshot();
        let end = current.len_bytes();
        rejoined.replace(&current, end..end, part).unwrap();
    }
    let rejoined = rejoined.snapshot();
    assert!(base.same_text(&rejoined));
    assert!(rejoined.same_text(&base));
    assert!(!rejoined.same_revision(&base));

    buffer.replace(&restored, 0..original.len(), "").unwrap();
    let cleared = buffer.snapshot();
    assert!(cleared.matches_bytes(b""));
    assert!(cleared.same_text(&Buffer::new("").snapshot()));
}

#[test]
fn grouped_replacements_publish_once_and_leave_invalid_batches_unapplied() {
    let original = "A🐝\r\nkeep\r\n🐾B";
    let mut buffer = Buffer::new(original);
    let base = buffer.snapshot();
    let first = original.find('🐝').unwrap();
    let last = original.find('🐾').unwrap();
    assert_eq!(
        buffer.replace_many(&base, [(first..first + 4, "!"), (last + 1..last + 4, "?")]),
        Err(EditError::InvalidRange)
    );
    assert_eq!(
        buffer.replace_many(&base, [(first..last, "!"), (first..first + 4, "?")]),
        Err(EditError::InvalidRange)
    );
    assert!(buffer.is_current(&base));
    buffer
        .replace_many(&base, [(first..first + 4, "é"), (last..last + 4, "")])
        .unwrap();
    let changed = buffer.snapshot();
    assert_eq!(read(&changed, 0..changed.len_bytes()), "Aé\r\nkeep\r\nB");
    assert_eq!(read(&base, 0..base.len_bytes()), original);
    assert_eq!(
        buffer.replace_many(&base, [(first..first + 4, "!")]),
        Err(EditError::StaleSnapshot)
    );
    assert!(buffer.is_current(&changed));

    let mut adjacent = Buffer::new("ab");
    let base = adjacent.snapshot();
    adjacent
        .replace_many(&base, [(0..1, ""), (1..2, "")])
        .unwrap();
    let empty = adjacent.snapshot();
    adjacent
        .replace_many(&empty, [(0..0, "a"), (0..0, "b")])
        .unwrap();
    assert_eq!(read(&adjacent.snapshot(), 0..2), "ab");
}

#[test]
fn a_small_window_can_be_read_and_edited_inside_a_long_line() {
    let mut text = "x".repeat(4 * 1024 * 1024);
    text.push_str("😀tail");
    let mut buffer = Buffer::from_reader(text.as_bytes()).unwrap();
    let original = buffer.snapshot();
    let tail = original.len_bytes() - 8;

    assert_eq!(original.line_count(), 1);
    assert_eq!(read(&original, tail..original.len_bytes()), "😀tail");
    buffer.replace(&original, tail..tail + 4, "✔").unwrap();
    let edited = buffer.snapshot();
    assert_eq!(read(&edited, tail..edited.len_bytes()), "✔tail");
    assert_eq!(original.line_bytes(0..1), Some(0..text.len()));
}
