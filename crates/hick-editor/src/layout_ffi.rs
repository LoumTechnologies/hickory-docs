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
