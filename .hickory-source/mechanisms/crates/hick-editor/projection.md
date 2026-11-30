<projected:doc xmlns:projected="http://www.hickorydocs.com/1.0">
# Lay out rich content against exact source

For maintainers embedding an editor that receives rich content from a
parser or editor service. The reader can see text before decorations
arrive. A later projection can give a block a different measured height
and assign inline styling while the source snapshot remains authoritative.

## Index the blocks and keep ordinary rows implicit

Give each projected block a complete, non-overlapping range of logical source
lines and a positive measured height. Walk the supplied blocks once. Compute
the gap from the last block's position and the default line height. Store just
the blocks so the index is small on documents with mostly ordinary text. A
checked construction step catches invalid coordinates before layout starts.

<projected:copy id="editor-layout-build">
use crate::Snapshot;
use std::ops::Range;

/// A source-aligned replacement block measured in host layout units.
pub struct Block {
    pub lines: Range<usize>,
    pub height: u64,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum LayoutError {
    InvalidHeight,
    InvalidLines,
    Overflow,
}

#[derive(Clone, Debug, Eq, PartialEq)]
pub struct Row {
    pub lines: Range<usize>,
    pub top: u64,
    pub height: u64,
    /// Index into the host's block payload array.
    pub block: Option<usize>,
}

struct PositionedBlock {
    lines: Range<usize>,
    top: u64,
    bottom: u64,
}

/// A vertical layout bound to one immutable source revision. Ordinary rows
/// have no per-line storage. Space is proportional to replacement blocks.
pub struct Layout {
    source: Snapshot,
    line_height: u64,
    height: u64,
    blocks: Vec<PositionedBlock>,
}

impl Layout {
    /// Blocks must be sorted, non-overlapping and cover complete logical rows.
    /// A block may use less or more space than its source rows.
    pub fn new(
        source: &Snapshot,
        line_height: u64,
        blocks: impl IntoIterator<Item = Block>,
    ) -> Result<Self, LayoutError> {
        if line_height == 0 {
            return Err(LayoutError::InvalidHeight);
        }
        let line_count = source.line_count();
        let mut positioned = Vec::new();
        let mut line_end = 0;
        let mut bottom = 0;
        for block in blocks {
            if block.lines.start < line_end
                || block.lines.is_empty()
                || block.lines.end > line_count
            {
                return Err(LayoutError::InvalidLines);
            }
            if block.height == 0 {
                return Err(LayoutError::InvalidHeight);
            }
            let top = add_rows(bottom, block.lines.start - line_end, line_height)?;
            bottom = top.checked_add(block.height).ok_or(LayoutError::Overflow)?;
            line_end = block.lines.end;
            positioned.push(PositionedBlock {
                lines: block.lines,
                top,
                bottom,
            });
        }
        let height = add_rows(bottom, line_count - line_end, line_height)?;
        Ok(Self {
            source: source.clone(),
            line_height,
            height,
            blocks: positioned,
        })
    }

    pub fn matches(&self, source: &Snapshot) -> bool {
        self.source.same_revision(source)
    }

    pub fn height(&self) -> u64 {
        self.height
    }
}

fn add_rows(top: u64, rows: usize, line_height: u64) -> Result<u64, LayoutError> {
    (rows as u64)
        .checked_mul(line_height)
        .and_then(|height| top.checked_add(height))
        .ok_or(LayoutError::Overflow)
}

</projected:copy>

Seek by a block's source end to map a caret into the current viewport. Seek
by its measured bottom to paint from an arbitrary vertical origin. A position
between blocks can use the last block's bottom and the default row size, even
if it lies near the end of a million-line document.

<projected:copy id="editor-layout-seek">
impl Layout {
    /// Return the visual row containing the source line, including when a
    /// replacement block represents multiple lines.
    pub fn row_for_line(&self, line: usize) -> Option<Row> {
        if line >= self.source.line_count() {
            return None;
        }
        let block_index = self.blocks.partition_point(|block| block.lines.end <= line);
        if self
            .blocks
            .get(block_index)
            .is_some_and(|block| block.lines.contains(&line))
        {
            Some(self.block_row(block_index))
        } else {
            let (line_origin, pixel_origin) = self.origin_before(block_index);
            Some(self.text_row(
                line,
                pixel_origin + (line - line_origin) as u64 * self.line_height,
            ))
        }
    }

    /// Resolve a vertical hit without walking preceding source lines.
    pub fn row_at(&self, y: u64) -> Option<Row> {
        if y >= self.height {
            return None;
        }
        let block_index = self.blocks.partition_point(|block| block.bottom <= y);
        if self
            .blocks
            .get(block_index)
            .is_some_and(|block| block.top <= y)
        {
            Some(self.block_row(block_index))
        } else {
            let (line_origin, pixel_origin) = self.origin_before(block_index);
            let delta = (y - pixel_origin) / self.line_height;
            Some(self.text_row(
                line_origin + delta as usize,
                pixel_origin + delta * self.line_height,
            ))
        }
    }

    fn origin_before(&self, index: usize) -> (usize, u64) {
        if index == 0 {
            (0, 0)
        } else {
            let prev = &self.blocks[index - 1];
            (prev.lines.end, prev.bottom)
        }
    }

    fn block_row(&self, index: usize) -> Row {
        let block = &self.blocks[index];
        Row {
            lines: block.lines.clone(),
            top: block.top,
            height: block.bottom - block.top,
            block: Some(index),
        }
    }

    fn text_row(&self, line: usize, top: u64) -> Row {
        Row {
            lines: line..line + 1,
            top,
            height: self.line_height,
            block: None,
        }
    }
}
</projected:copy>

## Give the host measured geometry and source identity

Copy the measurements from the host into immutable Rust storage. Host-native
renderers retain their own widget and style payloads. Do not install a
projection if its source revision is obsolete.

<projected:copy id="editor-layout-ffi-ownership">
use crate::{
    Snapshot,
    layout::{Block, Layout, LiveLayout, Row},
};
use std::{ptr, slice};

#[repr(C)]
struct HickEditorBlock {
    first_line: usize,
    end_line: usize,
    height: u64,
}

#[repr(C)]
struct HickEditorLayoutRow {
    first_line: usize,
    end_line: usize,
    top: u64,
    height: u64,
    block_index: usize,
    is_block: i32,
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_layout_open(
    source: *const Snapshot,
    line_height: u64,
    blocks: *const HickEditorBlock,
    count: usize,
) -> *mut Layout {
    // SAFETY: the host keeps source live during the call.
    let Some(source) = (unsafe { source.as_ref() }) else {
        return ptr::null_mut();
    };
    let input = if count == 0 {
        &[]
    } else if blocks.is_null() || count > isize::MAX as usize / size_of::<HickEditorBlock>() {
        return ptr::null_mut();
    } else {
        // SAFETY: the caller supplies a readable array of count elements.
        unsafe { slice::from_raw_parts(blocks, count) }
    };
    let blocks = input.iter().map(|block| Block {
        lines: block.first_line..block.end_line,
        height: block.height,
    });
    match Layout::new(source, line_height, blocks) {
        Ok(layout) => Box::into_raw(Box::new(layout)),
        Err(_) => ptr::null_mut(),
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_layout_close(layout: *mut Layout) {
    if !layout.is_null() {
        // SAFETY: the owner releases the handle created by layout_open once.
        drop(unsafe { Box::from_raw(layout) });
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_layout_matches(
    layout: *const Layout,
    source: *const Snapshot,
) -> i32 {
    // SAFETY: the host keeps both immutable handles live.
    let (Some(layout), Some(source)) = (unsafe { layout.as_ref() }, unsafe { source.as_ref() })
    else {
        return 0;
    };
    i32::from(layout.matches(source))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_layout_height(layout: *const Layout) -> u64 {
    // SAFETY: the host keeps the immutable layout live.
    unsafe { layout.as_ref() }.map_or(0, Layout::height)
}

</projected:copy>

Return the source range, measured top and height, and host payload index for a
block. This lets a native view jump directly to its visible rows.

<projected:copy id="editor-layout-ffi-queries">
fn row_out(row: Option<Row>, out: &mut HickEditorLayoutRow) -> i32 {
    let Some(row) = row else { return 0 };
    *out = HickEditorLayoutRow {
        first_line: row.lines.start,
        end_line: row.lines.end,
        top: row.top,
        height: row.height,
        block_index: row.block.unwrap_or(0),
        is_block: i32::from(row.block.is_some()),
    };
    1
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_layout_row_at(
    layout: *const Layout,
    y: u64,
    out: *mut HickEditorLayoutRow,
) -> i32 {
    // SAFETY: the layout stays live and out is null or exclusively writable.
    let (Some(layout), Some(out)) = (unsafe { layout.as_ref() }, unsafe { out.as_mut() }) else {
        return 0;
    };
    row_out(layout.row_at(y), out)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_layout_row_for_line(
    layout: *const Layout,
    line: usize,
    out: *mut HickEditorLayoutRow,
) -> i32 {
    // SAFETY: the layout stays live and out is null or exclusively writable.
    let (Some(layout), Some(out)) = (unsafe { layout.as_ref() }, unsafe { out.as_mut() }) else {
        return 0;
    };
    row_out(layout.row_for_line(line), out)
}
</projected:copy>

## Exercise the same coordinates in both directions

A table or equation can shrink or grow the area its source occupies. Check
both directions across every edge in a fixture containing one of each.

<projected:copy id="editor-layout-bidirectional-test">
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

</projected:copy>

Check the exact source revision independently of the text bytes. Also exercise
overlapping block ranges, invalid heights, and integer overflow.

<projected:copy id="editor-layout-refusal-test">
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

</projected:copy>

The near-tail query exercises implicit ordinary rows with a sparse block
near the start. It checks coordinate correctness on the large source.

<projected:copy id="editor-layout-large-test">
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
</projected:copy>

## See what the native host does with the layout

The macOS fixture mounts the Rust-backed SwiftUI view. It supplies two inline
styles and measured block renderers for an equation and a table. It checks
that displaying this projection preserves the source exactly. Moving the
caret into projected source reveals the raw text. A post-edit attempt to
reinstall the old projection must fail. The fixture also checks late
installation while scrolled below both blocks.

<projected:copy id="editor-rich-mount">
import AppKit
import HickoryRustEditor
import SwiftUI

private enum PreviewError: Error {
    case source, render
}

@main
struct RichPreview {
    @MainActor
    static func main() {
        guard CommandLine.arguments.count == 2 else {
            FileHandle.standardError.write(Data("Usage: rich-preview NEW_OUTPUT_FOLDER\n".utf8))
            exit(2)
        }
        let folder = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory: true)
        do {
            try capture(in: folder)
        } catch {
            let message = "Rich preview failed for \(folder.path). Try a fresh folder from a signed-in macOS desktop. \(error)\n"
            FileHandle.standardError.write(Data(message.utf8))
            exit(1)
        }
    }

    @MainActor
    private static func capture(in folder: URL) throws {
        let source = """
        Model results

        The fitted coefficient is `one-third`.

        $$
        \\int_0^1 x^2 \\, dx = \\frac{1}{3}
        $$

        | Sample | Result |
        | --- | --- |
        | A | 0.33 |
        | B | 0.34 |

        The source stays editable.
        """
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        let font = NSFont.monospacedSystemFont(ofSize: 14, weight: .regular)
        guard let surface = RustEditorSurface(text: source, font: font) else { throw PreviewError.source }
        let window = NSWindow(contentRect: NSRect(x: 80, y: 80, width: 560, height: 275),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.title = "Rich editor projection"
        window.appearance = NSAppearance(named: .aqua)
        let host = NSHostingView(rootView: RustEditor(surface: surface))
        host.sizingOptions = []
        window.contentView = host
        window.makeKeyAndOrderFront(nil)
        defer { window.orderOut(nil) }
        host.layoutSubtreeIfNeeded()

        let snapshot = surface.editor.document.snapshot()
        let styles = [
            span("Model results", source: source, color: .labelColor, font: .monospacedSystemFont(ofSize: 14, weight: .bold)),
            span("`one-third`", source: source, color: .systemIndigo, font: font)
        ]
        let blocks = [
            EditorBlock(lines: 4..<7, height: 48) { rect in
                let equation = NSAttributedString(
                    string: "∫₀¹ x² dx = ⅓",
                    attributes: [.font: NSFont.systemFont(ofSize: 23), .foregroundColor: NSColor.labelColor]
                )
                equation.draw(at: NSPoint(x: rect.minX + (rect.width - equation.size().width) / 2,
                                           y: rect.minY + 10))
            },
            EditorBlock(lines: 8..<12, height: 84, draw: drawTable),
        ]
        guard surface.editor.present(source: snapshot, blocks: blocks, styles: styles),
              snapshot.string(in: 0..<snapshot.length) == source else { throw PreviewError.source }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        try render(surface.scroll, to: folder.appendingPathComponent("projected.png"))

        guard let equationSource = snapshot.line(5) else { throw PreviewError.source }
        surface.editor.setCaret(equationSource.lowerBound)
        try render(surface.scroll, to: folder.appendingPathComponent("source.png"))
        surface.editor.insertText(" ")
        let current = surface.editor.document.snapshot()
        guard !surface.editor.present(source: snapshot, blocks: blocks, styles: styles),
              let edited = current.string(in: 0..<current.length),
              edited == (source as NSString).replacingCharacters(in: NSRange(location: equationSource.lowerBound, length: 0), with: " ")
        else { throw PreviewError.source }
        // Make the viewport sit below both blocks and leave enough text beyond
        // the caret for the scroll view to absorb any change in block height.
        surface.editor.setCaret(current.length)
        surface.editor.insertText(String(repeating: "\nordinary text", count: 110))
        let longSource = surface.editor.document.snapshot()
        guard let middle = longSource.line(80) else { throw PreviewError.source }
        surface.editor.setCaret(middle.lowerBound)
        let selected = surface.editor.sourceSelection
        let beforeY = surface.scroll.contentView.bounds.origin.y
        let ordinaryHeight = NSLayoutManager().defaultLineHeight(for: font)
        let expectedShift = 48 + 84 - 7 * ordinaryHeight
        guard beforeY > 12 * ordinaryHeight,
              surface.editor.present(source: longSource, blocks: blocks, styles: styles),
              surface.editor.sourceSelection == selected,
              abs(surface.scroll.contentView.bounds.origin.y - beforeY - expectedShift) < 1
        else { throw PreviewError.source }

        print("Rendered a rich viewport, revealed source, refused stale geometry and retained the scrolled source position.")
    }

    private static func span(_ needle: String, source: String, color: NSColor, font: NSFont) -> EditorSpan {
        let range = (source as NSString).range(of: needle)
        return EditorSpan(range: range.location..<NSMaxRange(range), attributes: [.font: font, .foregroundColor: color])
    }

</projected:copy>

The host controls presentation inside a block's measured rectangle. This
fixture uses an AppKit-drawn table and a supplied equation display string.
Production still needs the existing table editor, math renderer and Markdown
parser wired to these primitives, along with platform-specific pointer and
editing behavior.

<projected:copy id="editor-rich-render">
    @MainActor
    private static func drawTable(_ rect: NSRect) {
        let width = min(rect.width, 340)
        let rowHeight = rect.height / 3
        let entries = [["Sample", "Result"], ["A", "0.33"], ["B", "0.34"]]
        for (row, columns) in entries.enumerated() {
            let y = rect.minY + CGFloat(row) * rowHeight
            for (column, title) in columns.enumerated() {
                let x = rect.minX + CGFloat(column) * width / 2
                let cell = NSRect(x: x, y: y, width: width / 2, height: rowHeight)
                (row == 0 ? NSColor.controlBackgroundColor : NSColor.textBackgroundColor).setFill()
                cell.fill()
                NSColor.separatorColor.setStroke()
                NSBezierPath(rect: cell.insetBy(dx: 0.25, dy: 0.25)).stroke()
                NSAttributedString(string: title, attributes: [
                    .font: NSFont.systemFont(ofSize: 13, weight: row == 0 ? .semibold : .regular),
                    .foregroundColor: NSColor.labelColor
                ]).draw(at: NSPoint(x: x + 8, y: y + 5))
            }
        }
    }

    @MainActor
    private static func render(_ view: NSView, to url: URL) throws {
        view.layoutSubtreeIfNeeded()
        guard let bitmap = view.bitmapImageRepForCachingDisplay(in: view.bounds) else { throw PreviewError.render }
        view.cacheDisplay(in: view.bounds, to: bitmap)
        guard let png = bitmap.representation(using: .png, properties: [:]) else { throw PreviewError.render }
        try png.write(to: url, options: .atomic)
    }
}
</projected:copy>


## Add measurements without rebuilding earlier geometry

The fixed layout above handles projections whose blocks arrive together. In
a scrolling editor, a native host measures wraps incrementally. Store each
measured block in a sparse ordered tree. Each subtree records how many source
lines it covers and how much height its blocks use. A coordinate combines
those totals with the height of the remaining ordinary rows. Replacing one
measurement updates the path to that block. Earlier visits do not need to be
sorted or laid out again.

Validate overlap and total height before touching the tree. The start line
identifies a measured block throughout the lifetime of the source revision.
A fixed hash of that line spreads node priorities for sequential or scattered
measurements without involving a random number generator.

<projected:copy id="editor-layout-incremental">
#[derive(Clone, Copy, Default)]
struct Coverage {
    lines: usize,
    height: u128,
}

impl Coverage {
    fn include(self, other: Self) -> Self {
        Self {
            lines: self.lines + other.lines,
            height: self.height + other.height,
        }
    }

    fn exclude(self, other: Self) -> Self {
        Self {
            lines: self.lines - other.lines,
            height: self.height - other.height,
        }
    }

    fn position(self, line: usize, line_height: u64) -> u128 {
        (line - self.lines) as u128 * u128::from(line_height) + self.height
    }
}

impl Block {
    fn coverage(&self) -> Coverage {
        Coverage {
            lines: self.lines.len(),
            height: u128::from(self.height),
        }
    }
}

type Tree = Option<Box<Measurement>>;

struct Measurement {
    block: Block,
    priority: u64,
    coverage: Coverage,
    left: Tree,
    right: Tree,
}

impl Measurement {
    fn new(block: Block) -> Box<Self> {
        let mut hash = (block.lines.start as u64).wrapping_add(0x9e3779b97f4a7c15);
        hash = (hash ^ (hash >> 30)).wrapping_mul(0xbf58476d1ce4e5b9);
        hash = (hash ^ (hash >> 27)).wrapping_mul(0x94d049bb133111eb);
        Box::new(Self {
            priority: hash ^ (hash >> 31),
            coverage: block.coverage(),
            block,
            left: None,
            right: None,
        })
    }

    fn total(tree: &Tree) -> Coverage {
        tree.as_ref()
            .map_or(Coverage::default(), |node| node.coverage)
    }

    fn update(&mut self) {
        self.coverage = Self::total(&self.left)
            .include(self.block.coverage())
            .include(Self::total(&self.right));
    }

    fn extremes(tree: &Tree, toward_right: bool) -> Option<&Block> {
        let mut node = tree.as_deref()?;
        while let Some(next) = if toward_right {
            &node.right
        } else {
            &node.left
        } {
            node = next;
        }
        Some(&node.block)
    }

    fn split(tree: Tree, key: usize) -> (Tree, Tree) {
        let Some(mut node) = tree else {
            return (None, None);
        };
        if node.block.lines.start < key {
            let (left, right) = Self::split(node.right.take(), key);
            node.right = left;
            node.update();
            (Some(node), right)
        } else {
            let (left, right) = Self::split(node.left.take(), key);
            node.left = right;
            node.update();
            (left, Some(node))
        }
    }

    fn insert(tree: Tree, mut added: Box<Self>) -> Box<Self> {
        let Some(mut node) = tree else { return added };
        if added.priority > node.priority {
            (added.left, added.right) = Self::split(Some(node), added.block.lines.start);
            added.update();
            added
        } else {
            let side = if added.block.lines.start < node.block.lines.start {
                &mut node.left
            } else {
                &mut node.right
            };
            *side = Some(Self::insert(side.take(), added));
            node.update();
            node
        }
    }

    fn join(left: Tree, right: Tree) -> Tree {
        let (mut left, mut right) = match (left, right) {
            (None, tree) | (tree, None) => return tree,
            (Some(left), Some(right)) => (left, right),
        };
        if left.priority > right.priority {
            left.right = Self::join(left.right.take(), Some(right));
            left.update();
            Some(left)
        } else {
            right.left = Self::join(Some(left), right.left.take());
            right.update();
            Some(right)
        }
    }

    fn remove(tree: Tree, key: usize) -> Tree {
        let mut node = tree?;
        let start = node.block.lines.start;
        if key == start {
            return Self::join(node.left, node.right);
        }
        let side = if key < start {
            &mut node.left
        } else {
            &mut node.right
        };
        *side = Self::remove(side.take(), key);
        node.update();
        Some(node)
    }
}

/// Sparse, incrementally measured geometry for one exact source revision.
/// Returned block rows carry their start line as the stable block identifier.
pub struct LiveLayout {
    source: Snapshot,
    line_height: u64,
    height: u64,
    blocks: Tree,
}

impl LiveLayout {
    pub fn new(source: &Snapshot, line_height: u64) -> Result<Self, LayoutError> {
        if line_height == 0 {
            return Err(LayoutError::InvalidHeight);
        }
        Ok(Self {
            source: source.clone(),
            line_height,
            height: add_rows(0, source.line_count(), line_height)?,
            blocks: None,
        })
    }

    pub fn matches(&self, source: &Snapshot) -> bool {
        self.source.same_revision(source)
    }

    pub fn height(&self) -> u64 {
        self.height
    }

    fn neighbors(&self, key: usize) -> (Option<&Block>, Option<&Block>, Option<&Block>) {
        use std::cmp::Ordering;
        let (mut previous, mut next) = (None, None);
        let mut tree = &self.blocks;
        while let Some(node) = tree {
            match key.cmp(&node.block.lines.start) {
                Ordering::Less => {
                    next = Some(&node.block);
                    tree = &node.left;
                }
                Ordering::Greater => {
                    previous = Some(&node.block);
                    tree = &node.right;
                }
                Ordering::Equal => {
                    return (
                        Measurement::extremes(&node.left, true).or(previous),
                        Some(&node.block),
                        Measurement::extremes(&node.right, false).or(next),
                    );
                }
            }
        }
        (previous, None, next)
    }

    pub fn set(&mut self, block: Block) -> Result<(), LayoutError> {
        let key = block.lines.start;
        let (previous, old, next) = self.neighbors(key);
        if block.lines.is_empty()
            || block.lines.end > self.source.line_count()
            || previous.is_some_and(|item| item.lines.end > key)
            || next.is_some_and(|item| item.lines.start < block.lines.end)
        {
            return Err(LayoutError::InvalidLines);
        }
        if block.height == 0 {
            return Err(LayoutError::InvalidHeight);
        }
        let coverage = Measurement::total(&self.blocks)
            .exclude(old.map_or(Coverage::default(), Block::coverage))
            .include(block.coverage());
        let height = self.checked_height(coverage)?;
        if old.is_some() {
            self.blocks = Measurement::remove(self.blocks.take(), key);
        }
        self.blocks = Some(Measurement::insert(
            self.blocks.take(),
            Measurement::new(block),
        ));
        self.height = height;
        Ok(())
    }

    pub fn remove(&mut self, first_line: usize) -> Result<(), LayoutError> {
        let (_, old, _) = self.neighbors(first_line);
        let Some(old) = old else { return Ok(()) };
        let coverage = Measurement::total(&self.blocks).exclude(old.coverage());
        let height = self.checked_height(coverage)?;
        self.blocks = Measurement::remove(self.blocks.take(), first_line);
        self.height = height;
        Ok(())
    }

    fn checked_height(&self, coverage: Coverage) -> Result<u64, LayoutError> {
        u64::try_from(coverage.position(self.source.line_count(), self.line_height))
            .map_err(|_| LayoutError::Overflow)
    }

    pub fn row_for_line(&self, line: usize) -> Option<Row> {
        if line >= self.source.line_count() {
            return None;
        }
        let mut before = Coverage::default();
        let mut tree = &self.blocks;
        while let Some(node) = tree {
            let block = &node.block;
            if line < block.lines.start {
                tree = &node.left;
                continue;
            }
            before = before.include(Measurement::total(&node.left));
            if block.lines.contains(&line) {
                return Some(self.block_row(block, before));
            }
            before = before.include(block.coverage());
            tree = &node.right;
        }
        Some(self.text_row(line, before.position(line, self.line_height) as u64))
    }

    pub fn row_at(&self, y: u64) -> Option<Row> {
        if y >= self.height {
            return None;
        }
        let mut before = Coverage::default();
        let mut origin = (0, 0);
        let mut tree = &self.blocks;
        while let Some(node) = tree {
            let block = &node.block;
            let through_left = before.include(Measurement::total(&node.left));
            let top = through_left.position(block.lines.start, self.line_height) as u64;
            if y < top {
                tree = &node.left;
            } else if y - top < block.height {
                return Some(self.block_row(block, through_left));
            } else {
                origin = (block.lines.end, top + block.height);
                before = through_left.include(block.coverage());
                tree = &node.right;
            }
        }
        let delta = (y - origin.1) / self.line_height;
        Some(self.text_row(
            origin.0 + delta as usize,
            origin.1 + delta * self.line_height,
        ))
    }

    fn block_row(&self, block: &Block, before: Coverage) -> Row {
        Row {
            lines: block.lines.clone(),
            top: before.position(block.lines.start, self.line_height) as u64,
            height: block.height,
            block: Some(block.lines.start),
        }
    }

    fn text_row(&self, line: usize, top: u64) -> Row {
        Row {
            lines: line..line + 1,
            top,
            height: self.line_height,
            block: None,
        }
    }
}
</projected:copy>

<projected:file path="crates/hick-editor/src/layout.rs"><projected:paste select="#editor-layout-build"/><projected:paste select="#editor-layout-seek"/><projected:paste select="#editor-layout-incremental"/></projected:file>

## Publish one measured block through the host ABI

The mutable projection has its own handle. A host keeps it and its wrap
fragments on the editor thread. Each successful change leaves the old
source revision intact and makes the new coordinates available immediately.

<projected:copy id="editor-layout-incremental-ffi">
#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_live_layout_open(
    source: *const Snapshot,
    line_height: u64,
) -> *mut LiveLayout {
    let Some(source) = (unsafe { source.as_ref() }) else {
        return ptr::null_mut();
    };
    LiveLayout::new(source, line_height)
        .map(|layout| Box::into_raw(Box::new(layout)))
        .unwrap_or(ptr::null_mut())
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_live_layout_close(layout: *mut LiveLayout) {
    if !layout.is_null() {
        drop(unsafe { Box::from_raw(layout) });
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_live_layout_matches(
    layout: *const LiveLayout,
    source: *const Snapshot,
) -> i32 {
    let (Some(layout), Some(source)) = (unsafe { layout.as_ref() }, unsafe { source.as_ref() })
    else {
        return 0;
    };
    i32::from(layout.matches(source))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_live_layout_height(layout: *const LiveLayout) -> u64 {
    unsafe { layout.as_ref() }.map_or(0, LiveLayout::height)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_live_layout_set(
    layout: *mut LiveLayout,
    first_line: usize,
    end_line: usize,
    height: u64,
) -> i32 {
    let Some(layout) = (unsafe { layout.as_mut() }) else {
        return 0;
    };
    i32::from(
        layout
            .set(Block {
                lines: first_line..end_line,
                height,
            })
            .is_ok(),
    )
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_live_layout_remove(
    layout: *mut LiveLayout,
    first_line: usize,
) -> i32 {
    unsafe { layout.as_mut() }.map_or(0, |layout| i32::from(layout.remove(first_line).is_ok()))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_live_layout_row_at(
    layout: *const LiveLayout,
    y: u64,
    out: *mut HickEditorLayoutRow,
) -> i32 {
    let (Some(layout), Some(out)) = (unsafe { layout.as_ref() }, unsafe { out.as_mut() }) else {
        return 0;
    };
    row_out(layout.row_at(y), out)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hick_editor_live_layout_row_for_line(
    layout: *const LiveLayout,
    line: usize,
    out: *mut HickEditorLayoutRow,
) -> i32 {
    let (Some(layout), Some(out)) = (unsafe { layout.as_ref() }, unsafe { out.as_mut() }) else {
        return 0;
    };
    row_out(layout.row_for_line(line), out)
}
</projected:copy>

<projected:file path="crates/hick-editor/src/layout_ffi.rs"><projected:paste select="#editor-layout-ffi-ownership"/><projected:paste select="#editor-layout-ffi-queries"/><projected:paste select="#editor-layout-incremental-ffi"/></projected:file>
## Compare incremental coordinates with a fresh projection

Visit scattered source ranges and replace or remove earlier measurements.
Compare the growing tree with the fixed layout in both directions. A second
witness checks that a refused edit leaves existing geometry usable.

<projected:copy id="editor-layout-incremental-witness">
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
</projected:copy>

<projected:file path="crates/hick-editor/tests/layout.rs"><projected:paste select="#editor-layout-bidirectional-test"/><projected:paste select="#editor-layout-refusal-test"/><projected:paste select="#editor-layout-large-test"/><projected:paste select="#editor-layout-incremental-witness"/></projected:file>
<projected:file path="crates/hick-editor/examples/macos-rich.swift"><projected:paste select="#editor-rich-mount"/><projected:paste select="#editor-rich-render"/></projected:file>

Run the focused layout witness with `cargo test --locked -p hick-editor --test layout`.
Build the Rust archive and Swift package as shown in the [SwiftUI chapter](macos-host.md),
then run the mounted fixture from a signed-in macOS desktop.

```sh
target/editor-host/swift/release/rich-preview target/editor-host/rich-capture
```

The capture directory must be new.

</projected:doc>
