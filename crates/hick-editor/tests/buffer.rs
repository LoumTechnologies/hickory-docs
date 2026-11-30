use hick_editor::{Buffer, Change, EditError, Snapshot};

fn read(snapshot: &Snapshot, bytes: std::ops::Range<usize>) -> String {
    snapshot.chunks(bytes).unwrap().collect()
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
