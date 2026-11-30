use hick_editor::{Buffer, Snapshot};
use std::{hint::black_box, time::Instant};

const DEMO: &str = include_str!("../../../examples/projects/blazor-todos/README.md");
const SAMPLE_COUNT: usize = 2_000;

fn main() {
    if std::env::args().nth(1).as_deref() == Some("--search-only") {
        search_workloads();
        return;
    }
    run("blazor", DEMO);
    let repeated = DEMO.repeat(128);
    run("blazor × 128", &repeated);
    compare_tail_edit(&repeated);
    run("single 32 MiB line", &"x".repeat(32 * 1024 * 1024));
}

fn search_workloads() {
    {
        let mut text = "opening-marker ".to_string();
        text.push_str(&"café 🐝".repeat(10_000_000));
        text.push_str(" terminal-marker");
        let source = Buffer::new(&text).snapshot();
        drop(text);
        measure_search("single 100 MB line, first match", &source, "opening-marker", 25, 1, Some(0));
        let tail = source.len_utf16() - "terminal-marker".len();
        measure_search("single 100 MB line, tail match", &source, "terminal-marker", 15, 1, Some(tail));
    }
    {
        let mut text = "row café 🐝\r\n".repeat(1_000_000);
        text.push_str("terminal-marker");
        let source = Buffer::new(&text).snapshot();
        drop(text);
        assert_eq!(source.line_count(), 1_000_001);
        let tail = source.len_utf16() - "terminal-marker".len();
        measure_search("million CRLF lines, tail match", &source, "terminal-marker", 25, 1, Some(tail));
    }
    let source = Buffer::new(&"🐝é identifier,".repeat(10_000)).snapshot();
    measure_search("dense Unicode matches", &source, "identifier", 100, 10_000, None);
}

fn measure_search(
    name: &str,
    source: &Snapshot,
    query: &str,
    samples: usize,
    expected_count: usize,
    stop_at: Option<usize>,
) {
    let mut times = Vec::with_capacity(samples);
    for _ in 0..samples {
        let mut count = 0;
        let begin = Instant::now();
        source
            .visit_literal_matches_utf16(0..source.len_utf16(), black_box(query), |range| {
                count += 1;
                if let Some(offset) = stop_at {
                    assert_eq!(range, offset..offset + query.len());
                    return false;
                }
                black_box(range);
                true
            })
            .unwrap();
        times.push(begin.elapsed());
        assert_eq!(count, expected_count);
    }
    times.sort_unstable();
    println!(
        "{name}: {} bytes, {} matches, p50 {:.3} ms, p95 {:.3} ms",
        source.len_bytes(),
        expected_count,
        times[samples / 2].as_secs_f64() * 1000.0,
        times[samples * 95 / 100].as_secs_f64() * 1000.0,
    );
}

fn compare_tail_edit(text: &str) {
    let mut buffer = Buffer::new(text);
    let baseline = buffer.snapshot();
    let offset = text.bytes().rposition(|byte| byte.is_ascii()).unwrap();
    let replacement = if text.as_bytes()[offset] == b'X' {
        "Y"
    } else {
        "X"
    };
    buffer
        .replace(&baseline, offset..offset + 1, replacement)
        .unwrap();
    let edited = buffer.snapshot();
    let samples = 200;
    let start = Instant::now();
    for _ in 0..samples {
        assert!(!black_box(&edited).matches_bytes(black_box(text.as_bytes())));
        assert!(!black_box(&edited).same_text(black_box(&baseline)));
    }
    println!(
        "blazor × 128: tail edit against saved bytes and previous snapshot {:.2} µs per pair",
        start.elapsed().as_secs_f64() * 1_000_000.0 / f64::from(samples)
    );

    buffer
        .replace(&edited, offset..offset + 1, &text[offset..offset + 1])
        .unwrap();
    let undone = buffer.snapshot();
    assert!(!undone.same_revision(&baseline));
    let start = Instant::now();
    for _ in 0..samples {
        assert!(black_box(&undone).matches_bytes(black_box(text.as_bytes())));
    }
    let contiguous = start.elapsed();
    let start = Instant::now();
    for _ in 0..samples {
        assert!(black_box(&undone).same_text(black_box(&baseline)));
    }
    println!(
        "blazor × 128: undo equality against contiguous bytes {:.2} µs, retained snapshot {:.2} µs",
        contiguous.as_secs_f64() * 1_000_000.0 / f64::from(samples),
        start.elapsed().as_secs_f64() * 1_000_000.0 / f64::from(samples),
    );
}

fn run(name: &str, text: &str) {
    let start = Instant::now();
    let mut buffer = Buffer::new(black_box(text));
    let open = start.elapsed();
    let source = buffer.snapshot();
    let mut samples = Vec::with_capacity(SAMPLE_COUNT);
    for index in 0..SAMPLE_COUNT {
        let start = Instant::now();
        let current = buffer.snapshot();
        let mut offset = current.len_utf16() * (index + 1) / SAMPLE_COUNT;
        let caret = loop {
            if let Some(byte) = current.utf16_to_byte(offset) {
                break byte;
            }
            offset -= 1;
        };
        let edit = buffer.replace(&current, caret..caret, "é").unwrap();
        let edited = buffer.snapshot();
        let mut end = (caret + 4096).min(edited.len_bytes());
        while edited.byte_to_utf16(end).is_none() {
            end -= 1;
        }
        for chunk in edited.chunks(caret..end).unwrap() {
            black_box(chunk);
        }
        buffer.replace(&edited, edit.after, "").unwrap();
        samples.push(start.elapsed().as_nanos());
    }
    samples.sort_unstable();
    println!(
        "{name}: {} bytes, {} lines, open {:.2} ms, edit/read/undo p50 {:.2} µs, p95 {:.2} µs",
        source.len_bytes(),
        source.line_count(),
        open.as_secs_f64() * 1000.0,
        samples[SAMPLE_COUNT / 2] as f64 / 1000.0,
        samples[SAMPLE_COUNT * 95 / 100] as f64 / 1000.0,
    );
}
