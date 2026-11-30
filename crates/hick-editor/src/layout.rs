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
