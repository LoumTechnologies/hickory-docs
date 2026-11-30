use hick_editor::{
    Buffer,
    layout::{Block, Layout, LayoutError, LiveLayout, Row},
};

#[test]
fn projects_growing_and_shrinking_blocks_in_both_directions() {
    let source = Buffer::new("zero\none\ntwo\nthree\nfour\nfive\nsix\n").snapshot();
    let layout = Layout::new(
        &source,
        10,
        [
            Block {
                lines: 1..3,
                height: 44,
            },
            Block {
                lines: 4..7,
                height: 3,
            },
        ],
    )
    .unwrap();
    assert_eq!(layout.height(), 77);
    let expected = [
        Row {
            lines: 0..1,
            top: 0,
            height: 10,
            block: None,
        },
        Row {
            lines: 1..3,
            top: 10,
            height: 44,
            block: Some(0),
        },
        Row {
            lines: 3..4,
            top: 54,
            height: 10,
            block: None,
        },
        Row {
            lines: 4..7,
            top: 64,
            height: 3,
            block: Some(1),
        },
        Row {
            lines: 7..8,
            top: 67,
            height: 10,
            block: None,
        },
    ];
    for row in expected {
        for y in row.top..row.top + row.height {
            assert_eq!(layout.row_at(y), Some(row.clone()));
        }
        for line in row.lines.clone() {
            assert_eq!(layout.row_for_line(line), Some(row.clone()));
        }
    }
    assert_eq!(layout.row_at(77), None);
    assert_eq!(layout.row_for_line(8), None);
}

#[test]
fn rejects_stale_authority_overlapping_ranges_and_coordinate_overflow() {
    let mut buffer = Buffer::new("a\nb\nc");
    let source = buffer.snapshot();
    let layout = Layout::new(&source, 10, []).unwrap();
    assert!(layout.matches(&source));
    assert!(!layout.matches(&Buffer::new("a\nb\nc").snapshot()));
    buffer.replace(&source, 0..1, "new").unwrap();
    assert!(!layout.matches(&buffer.snapshot()));
    assert_eq!(layout.row_at(29).unwrap().lines, 2..3);
    assert!(matches!(
        Layout::new(&source, 0, []),
        Err(LayoutError::InvalidHeight)
    ));
    assert!(matches!(
        Layout::new(&source, u64::MAX, []),
        Err(LayoutError::Overflow)
    ));
    assert!(matches!(
        Layout::new(
            &source,
            10,
            [
                Block {
                    lines: 0..2,
                    height: 5
                },
                Block {
                    lines: 1..3,
                    height: 5
                }
            ],
        ),
        Err(LayoutError::InvalidLines),
    ));
}

#[test]
fn resolves_near_the_end_of_a_large_document_with_sparse_blocks() {
    let text = "x\n".repeat(1_000_000);
    let source = Buffer::new(&text).snapshot();
    let layout = Layout::new(
        &source,
        20,
        [Block {
            lines: 1..3,
            height: 79,
        }],
    )
    .unwrap();
    let tail = layout.row_for_line(1_000_000).unwrap();
    assert_eq!(tail.top, 20_000_039);
    assert_eq!(layout.row_at(tail.top + 19), Some(tail));
}
#[test]
fn incrementally_measures_scattered_blocks_and_resolves_the_same_rows_as_fixed_layout() {
    let source = Buffer::new(&"x\n".repeat(1_000_000)).snapshot();
    let mut live = LiveLayout::new(&source, 12).unwrap();
    let mut measurements = std::collections::BTreeMap::new();
    const COUNT: usize = 20_000;
    for index in 0..COUNT {
        let first = ((index * 3_557) % COUNT) * 48;
        let height = (index % 56 + 1) as u64;
        live.set(Block {
            lines: first..first + 3,
            height,
        })
        .unwrap();
        measurements.insert(first, (first + 3, height));
    }
    for first in (0..COUNT * 48).step_by(48 * 7) {
        live.remove(first).unwrap();
        measurements.remove(&first);
    }
    for first in (48..COUNT * 48).step_by(48 * 13) {
        live.set(Block {
            lines: first..first + 4,
            height: 19,
        })
        .unwrap();
        measurements.insert(first, (first + 4, 19));
    }
    let fixed = Layout::new(
        &source,
        12,
        measurements.iter().map(|(&first, &(end, height))| Block {
            lines: first..end,
            height,
        }),
    )
    .unwrap();
    assert!(live.matches(&source));
    assert_eq!(live.height(), fixed.height());
    for line in (0..source.line_count())
        .step_by(29)
        .chain([source.line_count() - 1])
    {
        let mut expected = fixed.row_for_line(line).unwrap();
        expected.block = expected.block.map(|_| expected.lines.start);
        assert_eq!(live.row_for_line(line), Some(expected.clone()));
        assert_eq!(live.row_at(expected.top), Some(expected.clone()));
        assert_eq!(
            live.row_at(expected.top + expected.height - 1),
            Some(expected)
        );
    }
    assert_eq!(live.row_at(live.height()), None);
}

#[test]
fn refusing_incremental_overlap_or_overflow_preserves_earlier_measurements() {
    let source = Buffer::new("a\nb\nc").snapshot();
    let mut live = LiveLayout::new(&source, u64::MAX / 3).unwrap();
    live.set(Block {
        lines: 0..2,
        height: 1,
    })
    .unwrap();
    live.set(Block {
        lines: 2..3,
        height: u64::MAX - 1,
    })
    .unwrap();
    assert!(!live.matches(&Buffer::new("a\nb\nc").snapshot()));
    let before = live.row_for_line(2);
    assert_eq!(live.remove(0), Err(LayoutError::Overflow));
    assert_eq!(
        live.set(Block {
            lines: 0..3,
            height: 1
        }),
        Err(LayoutError::InvalidLines)
    );
    assert_eq!(
        live.set(Block {
            lines: 1..2,
            height: 1
        }),
        Err(LayoutError::InvalidLines)
    );
    assert_eq!(
        live.set(Block {
            lines: 0..2,
            height: 0
        }),
        Err(LayoutError::InvalidHeight)
    );
    assert_eq!(live.row_for_line(2), before);
    assert_eq!(live.row_at(u64::MAX - 1), before);
    assert_eq!(live.row_at(u64::MAX), None);
}
