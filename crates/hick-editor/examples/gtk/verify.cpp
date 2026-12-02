#include "rust_editor.hpp"
#include <pango/pangocairo.h>
#ifdef GDK_WINDOWING_X11
#include <gdk/x11/gdkx.h>
#endif

#ifdef HICK_EDITOR_GTK_ROOMS
#include "editor_room.hpp"
#endif

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <iomanip>
#include <sstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <source_location>
#include <tuple>
#include <utility>
#include <stdexcept>
#include <string>
#include <vector>

using namespace hick_editor::gtk4;

void require(bool passed, const char *message) {
    if (!passed)
        throw std::runtime_error(message);
}

void check_text(GtkWidget *widget, const std::string &expected,
                std::source_location at = std::source_location::current()) {
    if (!hick_editor_snapshot_equal_bytes(editor_snapshot(widget),
            reinterpret_cast<const uint8_t *>(expected.data()), expected.size()))
        throw std::runtime_error("Unexpected source text at replay line " + std::to_string(at.line()));
}

GtkTextBuffer *native(GtkWidget *widget) {
    return gtk_text_view_get_buffer(editor_text_view(widget));
}

std::string clipboard_text(GtkWidget *editor, bool primary = false) {
    struct Transfer {
        GMainLoop *loop;
        gchar *text = nullptr;
    } transfer{g_main_loop_new(nullptr, FALSE)};
    auto *cancel = g_cancellable_new();
    const auto timeout = g_timeout_add(5000, +[](gpointer data) -> gboolean {
        g_cancellable_cancel(G_CANCELLABLE(data));
        return G_SOURCE_CONTINUE;
    }, cancel);
    auto *clipboard = primary ? gtk_widget_get_primary_clipboard(editor) : gtk_widget_get_clipboard(editor);
    gdk_clipboard_read_text_async(clipboard, cancel, +[](GObject *object, GAsyncResult *result, gpointer data) {
        auto &transfer = *static_cast<Transfer *>(data);
        transfer.text = gdk_clipboard_read_text_finish(GDK_CLIPBOARD(object), result, nullptr);
        g_main_loop_quit(transfer.loop);
    }, &transfer);
    g_main_loop_run(transfer.loop);
    g_source_remove(timeout);
    g_main_loop_unref(transfer.loop);
    g_object_unref(cancel);
    require(transfer.text, "Could not read the GTK clipboard");
    std::string value(transfer.text);
    g_free(transfer.text);
    return value;
}

void await_text(GtkWidget *widget, const std::string &expected) {
    const auto until = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < until) {
        if (hick_editor_snapshot_equal_bytes(editor_snapshot(widget),
                reinterpret_cast<const uint8_t *>(expected.data()), expected.size()))
            return;
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(1000);
    }
    check_text(widget, expected);
}

GtkWidget *mount_widget(GtkWindow *window, GtkWidget *editor) {
    require(editor, "Could not open the Rust buffer");
    gtk_window_set_child(window, editor);
    gtk_window_present(window);
    for (int frame = 0; frame < 200 && gtk_widget_get_width(editor) == 0; ++frame) {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        g_usleep(2000);
    }
    require(gtk_widget_get_width(editor) > 0, "GTK did not allocate the mounted editor");
    return editor;
}

GtkWidget *mount(GtkWindow *window, const std::string &source) {
    return mount_widget(window, create_editor(source));
}

void settle_viewport() {
    for (int turn = 0; turn < 16; ++turn) {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        g_usleep(2000);
    }
}

// End a simulated gesture before issuing a new one: deliver the server's
// selection-release notifications while the old selection is still current.
void finish_native_gesture(GtkWidget *widget) {
    gdk_display_sync(gtk_widget_get_display(widget));
    while (g_main_context_iteration(nullptr, FALSE)) {}
}

std::vector<uint8_t> capture_widget(GtkWindow *window, GtkWidget *widget,
                                    const std::filesystem::path &path = {}, bool allow_pending = false,
                                    const std::filesystem::path &scene_path = {}) {
    const auto width = gtk_widget_get_width(widget), height = gtk_widget_get_height(widget);
    const std::unique_ptr<GdkPaintable, decltype(&g_object_unref)> paintable(
        gtk_widget_paintable_new(widget), g_object_unref);
    auto *snapshot = gtk_snapshot_new();
    gdk_paintable_snapshot(paintable.get(), GDK_SNAPSHOT(snapshot), width, height);
    const std::unique_ptr<GskRenderNode, decltype(&gsk_render_node_unref)> scene(
        gtk_snapshot_free_to_node(snapshot), gsk_render_node_unref);
    if (!scene && allow_pending) return {};
    require(bool(scene), "Could not capture the mounted GTK editor");
    if (!scene_path.empty())
        require(gsk_render_node_write_to_file(scene.get(), scene_path.c_str(), nullptr), "Could not retain the GTK render nodes");
    graphene_rect_t bounds;
    graphene_rect_init(&bounds, 0, 0, width, height);
    const std::unique_ptr<GdkTexture, decltype(&g_object_unref)> texture(
        gsk_renderer_render_texture(gtk_native_get_renderer(GTK_NATIVE(window)), scene.get(), &bounds),
        g_object_unref);
    require(bool(texture), "Could not render the GTK editor snapshot");
    if (!path.empty())
        require(gdk_texture_save_to_png(texture.get(), path.c_str()), "Could not save the GTK viewport");
    const auto stride = static_cast<size_t>(gdk_texture_get_width(texture.get())) * 4;
    std::vector<uint8_t> pixels(stride * gdk_texture_get_height(texture.get()));
    gdk_texture_download(texture.get(), pixels.data(), stride);
    return pixels;
}

// Capture the fixed parent viewport from the window scene, retaining child transforms.
std::vector<uint8_t> capture_physical_text_view(GtkWindow *window, GtkTextView *view,
    const std::filesystem::path &path, const std::filesystem::path &scene_path) {
    auto *parent = gtk_widget_get_parent(GTK_WIDGET(view));
    graphene_point_t origin{0, 0}, position{};
    require(GTK_IS_SCROLLED_WINDOW(parent) && gtk_widget_compute_point(parent, GTK_WIDGET(window), &origin, &position),
        "Physical capture needs a direct scrolled-window viewport");
    const auto width = gtk_widget_get_width(GTK_WIDGET(view)), height = gtk_widget_get_height(GTK_WIDGET(view));
    const std::unique_ptr<GdkPaintable, decltype(&g_object_unref)> paintable(gtk_widget_paintable_new(GTK_WIDGET(window)), g_object_unref);
    auto *snapshot = gtk_snapshot_new();
    gdk_paintable_snapshot(paintable.get(), GDK_SNAPSHOT(snapshot), gtk_widget_get_width(GTK_WIDGET(window)), gtk_widget_get_height(GTK_WIDGET(window)));
    const std::unique_ptr<GskRenderNode, decltype(&gsk_render_node_unref)> scene(gtk_snapshot_free_to_node(snapshot), gsk_render_node_unref);
    require(bool(scene), "Could not capture the physical window scene");
    if (!scene_path.empty()) require(gsk_render_node_write_to_file(scene.get(), scene_path.c_str(), nullptr), "Could not retain physical render nodes");
    graphene_rect_t bounds; graphene_rect_init(&bounds, position.x, position.y, width, height);
    const std::unique_ptr<GdkTexture, decltype(&g_object_unref)> texture(
        gsk_renderer_render_texture(gtk_native_get_renderer(GTK_NATIVE(window)), scene.get(), &bounds), g_object_unref);
    require(bool(texture), "Could not render the physical viewport");
    if (!path.empty()) require(gdk_texture_save_to_png(texture.get(), path.c_str()), "Could not save the physical viewport");
    const auto stride = size_t(gdk_texture_get_width(texture.get())) * 4;
    std::vector<uint8_t> pixels(stride * gdk_texture_get_height(texture.get()));
    gdk_texture_download(texture.get(), pixels.data(), stride); return pixels;
}

std::vector<uint8_t> capture_text_view(GtkWindow *window, GtkTextView *view,
                                     const std::filesystem::path &path = {}, const std::filesystem::path &scene_path = {}) {
    return capture_widget(window, GTK_WIDGET(view), path, false, scene_path);
}

std::pair<gint64, int> capture_ready_frame(GtkWindow *window, GtkWidget *widget, const std::filesystem::path &path) {
    const auto began = g_get_monotonic_time();
    const auto deadline = began + 500 * G_TIME_SPAN_MILLISECOND;
    int attempts = 0;
    for (;;) {
        ++attempts;
        if (!capture_widget(window, widget, path, true).empty())
            return {g_get_monotonic_time() - began, attempts};
        require(g_get_monotonic_time() < deadline, "GTK frame remained unavailable for 500 ms");
        while (g_main_context_iteration(nullptr, FALSE)) {}
        g_usleep(1000);
    }
}

// Match the editor's native viewport allocation; the independent stock buffer
// still owns all text behavior, selection, rendering and pointer conventions.
GtkTextView *mount_stock_view(GtkWindow *window, std::string_view text, GtkWrapMode wrap) {
    auto *stock = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_text_view_set_monospace(stock, TRUE);
    gtk_text_view_set_wrap_mode(stock, wrap);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(stock), text.data(), text.size());
    auto *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    auto *scroll = gtk_scrolled_window_new();
    gtk_widget_set_hexpand(scroll, TRUE);
    gtk_widget_set_vexpand(scroll, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_EXTERNAL);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(stock));
    gtk_box_append(GTK_BOX(box), scroll);
    gtk_box_append(GTK_BOX(box), gtk_scrollbar_new(GTK_ORIENTATION_VERTICAL, nullptr));
    mount_widget(window, box);
    return stock;
}

void check_native_action_parity(GtkWindow *window, const std::filesystem::path &directory = {}) {
    std::string source = "one café 😀 e\u0301 abc אבג ";
    for (int word = 0; word < 90; ++word)
        source += "wrap ";
    source += "\nsecond line\n";
    struct State {
        std::string text;
        int anchor, caret, x, y, height, viewport_width, viewport_height;
        std::vector<uint8_t> pixels;
    };
    const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *name) {
        auto *buffer = gtk_text_view_get_buffer(view);
        GtkTextIter start;
        gtk_text_buffer_get_start_iter(buffer, &start);
        gtk_text_buffer_place_cursor(buffer, &start);
        require(gtk_widget_grab_focus(GTK_WIDGET(view)), "Could not focus the GTK comparison view");
        std::vector<State> states;
        const auto capture = [&] {
            settle_viewport();
            GtkTextIter first, last, anchor, caret;
            gtk_text_buffer_get_bounds(buffer, &first, &last);
            gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
            gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
            const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_iter_get_text(&first, &last), g_free);
            GdkRectangle location, viewport;
            gtk_text_view_get_iter_location(view, &caret, &location);
            gtk_text_view_get_visible_rect(view, &viewport);
            const auto stem = std::string(name) + "-" + std::to_string(states.size() + 1);
            const auto path = directory.empty() ? std::filesystem::path{} : directory / (stem + ".png");
            states.push_back({text.get(), gtk_text_iter_get_offset(&anchor), gtk_text_iter_get_offset(&caret),
                location.x - viewport.x, location.y - viewport.y, location.height, viewport.width,
                viewport.height, capture_text_view(window, view, path)});
            if (!directory.empty()) {
                const auto &state = states.back();
                const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
                g_key_file_set_string(receipt.get(), "state", "text", state.text.c_str());
                g_key_file_set_integer(receipt.get(), "state", "anchorScalars", state.anchor);
                g_key_file_set_integer(receipt.get(), "state", "caretScalars", state.caret);
                g_key_file_set_integer(receipt.get(), "state", "caretX", state.x);
                g_key_file_set_integer(receipt.get(), "state", "caretY", state.y);
                g_key_file_set_integer(receipt.get(), "state", "caretHeight", state.height);
                g_key_file_set_integer(receipt.get(), "state", "viewportWidth", state.viewport_width);
                g_key_file_set_integer(receipt.get(), "state", "viewportHeight", state.viewport_height);
                require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr),
                        "Could not save the GTK observable state");
            }
            if (editor)
                check_text(editor, states.back().text);
        };
        const auto move = [&](GtkMovementStep step, int count, bool extend) {
            g_signal_emit_by_name(view, "move-cursor", step, count, extend ? TRUE : FALSE);
            capture();
        };
        capture();
        move(GTK_MOVEMENT_VISUAL_POSITIONS, 9, false);
        move(GTK_MOVEMENT_VISUAL_POSITIONS, 1, true);
        g_signal_emit_by_name(view, "backspace");
        capture();
        g_signal_emit_by_name(view, "insert-at-cursor", "🦀");
        capture();
        move(GTK_MOVEMENT_DISPLAY_LINES, 1, false);
        move(GTK_MOVEMENT_DISPLAY_LINE_ENDS, 1, true);
        move(GTK_MOVEMENT_WORDS, -1, true);
        g_signal_emit_by_name(view, "insert-at-cursor", " new ");
        capture();
        return states;
    };

    auto *stock = mount_stock_view(window, source, GTK_WRAP_WORD_CHAR);
    const auto expected = replay(stock, nullptr, "stock");
    auto *editor = mount(window, source);
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    const auto actual = replay(editor_text_view(editor), editor, "rust");
    for (size_t step = 0; step < expected.size(); ++step) {
        const auto &a = expected[step], &b = actual[step];
        const auto suffix = " at GTK action step " + std::to_string(step);
        if (a.text != b.text || a.anchor != b.anchor || a.caret != b.caret)
            throw std::runtime_error("Native text or directed selection differed" + suffix);
        if (a.x != b.x || a.y != b.y || a.height != b.height ||
            a.viewport_width != b.viewport_width || a.viewport_height != b.viewport_height)
            throw std::runtime_error("Native caret position or viewport size differed" + suffix);
        if (a.pixels != b.pixels)
            throw std::runtime_error("Native viewport pixels differed" + suffix);
    }
    std::cout << "Matched stock GTK text, selection, caret geometry and pixels for "
              << actual.size() << " action states\n";
}

struct VisibleSpot {
    std::string line;
    int inset;
    bool operator==(const VisibleSpot &) const = default;
};

VisibleSpot visible_spot(GtkTextView *view) {
    GdkRectangle viewport;
    gtk_text_view_get_visible_rect(view, &viewport);
    GtkTextIter first;
    int top;
    gtk_text_view_get_line_at_y(view, &first, viewport.y, &top);
    auto last = first;
    gtk_text_iter_forward_to_line_end(&last);
    auto *line = gtk_text_buffer_get_text(gtk_text_view_get_buffer(view), &first, &last, TRUE);
    VisibleSpot spot{line, viewport.y - top};
    g_free(line);
    return spot;
}

void check_scrolling(GtkWindow *window, bool wrap) {
    std::string source;
    const std::string continuation = wrap ? " " + std::string(110, 'x') : std::string{};
    for (int row = 0; row < 1200; ++row)
        source += "source row " + std::to_string(row) + continuation + '\n';
    auto *editor = mount(window, source);
    if (wrap)
        editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    auto *view = editor_text_view(editor);
    auto *pixels = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
    auto *rows = editor_source_rows(editor);
    auto *buffer = native(editor);
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 9);
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 3);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    settle_viewport();
    g_signal_emit_by_name(view, "move-viewport", GTK_SCROLL_PAGES, 1);
    settle_viewport();
    require(gtk_adjustment_get_value(rows) > 0, "GTK viewport movement did not update the source scrollbar");

    for (int window = 0; window < 4; ++window) {
        const auto previous = gtk_adjustment_get_value(rows);
        gtk_adjustment_set_value(pixels,
            gtk_adjustment_get_upper(pixels) - gtk_adjustment_get_page_size(pixels) - 3);
        const auto before = visible_spot(view);
        settle_viewport();
        require(gtk_adjustment_get_value(rows) > previous, "GTK scrolling stopped at a mounted window edge");
        require(visible_spot(view) == before, "Remount moved the top visible line or its pixel inset");
        require(gtk_text_buffer_get_line_count(buffer) <= 193, "Scrolling overfilled the native buffer");
    }
    const auto far = gtk_adjustment_get_value(rows);
    require(far > 300, "The native viewport stayed within the first source window");
    if (wrap) {
        const auto line = visible_spot(view).line;
        editor_set_native_wrap(editor, GTK_WRAP_NONE);
        settle_viewport();
        require(visible_spot(view).line == line, "Unwrapping moved to another logical source row");
        editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
        settle_viewport();
        require(visible_spot(view).line == line, "Wrapping moved to another logical source row");
    }
    g_signal_emit_by_name(view, "insert-at-cursor", "wrong");
    check_text(editor, source);
    for (int window = 0; window < 2; ++window) {
        const auto previous = gtk_adjustment_get_value(rows);
        gtk_adjustment_set_value(pixels, 0);
        settle_viewport();
        require(gtk_adjustment_get_value(rows) < previous, "GTK scrolling could not move to the preceding window");
    }
    gtk_adjustment_set_value(rows, 0);
    settle_viewport();
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
    require(gtk_text_iter_get_offset(&caret) == 3 && gtk_text_iter_get_offset(&anchor) == 9,
            "Scrolling changed the directed source selection");

    gtk_adjustment_set_value(rows, 800);
    settle_viewport();
    require(!gtk_text_buffer_get_has_selection(buffer), "Expected selection to lie outside the mounted window");
    g_signal_emit_by_name(view, "cut-clipboard");
    require(clipboard_text(editor) == source.substr(3, 6), "Cut ignored the offscreen source selection");
    check_text(editor, source.substr(0, 3) + source.substr(9));
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    check_text(editor, source);
}

// Exercise the GTK preedit signal and the buffer actions used to commit it.
// The signal replay checks the host's edit and layout boundaries.
void check_composition(GtkWindow *window, bool balanced = false) {
    auto *stock = GTK_TEXT_VIEW(gtk_text_view_new());
    auto *stock_buffer = gtk_text_view_get_buffer(stock);
    gtk_text_buffer_set_text(stock_buffer, "!😀head\n", -1);
    mount_widget(window, GTK_WIDGET(stock));
    settle_viewport();
    GtkTextIter stock_anchor, stock_caret;
    gtk_text_buffer_get_iter_at_offset(stock_buffer, &stock_anchor, 1);
    gtk_text_buffer_get_iter_at_offset(stock_buffer, &stock_caret, 2);
    gtk_text_buffer_select_range(stock_buffer, &stock_caret, &stock_anchor);
    settle_viewport();
    require(gtk_text_buffer_get_has_selection(stock_buffer),
            "Stock GTK lost its selection during event processing; check desktop focus and selection ownership");
    const std::string source = "😀head\r\n";
    std::string tail;
    for (int n = 0; n < 900; ++n) tail += "row " + std::to_string(n) + "\r\n";
    auto *editor = mount(window, source + tail);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    auto *rows = editor_source_rows(editor);
    g_signal_emit_by_name(view, "insert-at-cursor", "!");
    const auto before = "!" + source + tail;
    const auto select_emoji = [&] {
        GtkTextIter first, last;
        gtk_text_buffer_get_iter_at_offset(buffer, &first, 1);
        gtk_text_buffer_get_iter_at_offset(buffer, &last, 2);
        gtk_text_buffer_select_range(buffer, &last, &first);
    };
    select_emoji();
    for (const char *candidate : {"候補", "確認"}) {
        g_signal_emit_by_name(view, "preedit-changed", candidate);
        require(gtk_text_buffer_get_has_selection(buffer), "GTK preedit notification cleared the selection");
        gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
        require(gtk_text_buffer_get_has_selection(buffer), "GTK composition Undo cleared the selection");
        g_signal_emit_by_name(view, "cut-clipboard");
        require(gtk_text_buffer_get_has_selection(buffer), "GTK composition Cut cleared the selection");
        check_text(editor, before);
    }
    if (balanced) editor_set_prose_wrap(editor, true);
    else editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    editor_set_native_wrap(editor, GTK_WRAP_CHAR);
    gtk_adjustment_set_value(rows, 800);
    settle_viewport();
    require(!editor_reveal(editor, 0), "GTK revealed source during native preedit");
    require(gtk_text_view_get_wrap_mode(view) == GTK_WRAP_NONE,
            "GTK rebuilt the composing viewport");
    require(gtk_text_buffer_get_has_selection(buffer), "GTK composing layout changed the selection");
    g_signal_emit_by_name(view, "preedit-changed", "");
    settle_viewport();
    require(gtk_text_view_get_wrap_mode(view) == GTK_WRAP_CHAR && gtk_adjustment_get_value(rows) >= 790,
            "GTK did not apply the latest layout requests after cancel");
    check_text(editor, before);

    require(editor_reveal(editor, 0), "Could not return to the GTK composition selection");
    select_emoji();
    g_signal_emit_by_name(view, "preedit-changed", "候補");
    if (balanced) editor_set_prose_wrap(editor, true);
    else editor_set_native_wrap(editor, GTK_WRAP_WORD);
    // Replay the GtkTextBuffer user action emitted by a committed IM candidate.
    g_signal_emit_by_name(view, "preedit-changed", "");
    require(gtk_text_view_get_wrap_mode(view) == GTK_WRAP_CHAR,
            "GTK changed the wrap mode inside the native input event");
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
    gtk_text_buffer_insert_at_cursor(buffer, "仮", -1);
    gtk_text_buffer_end_user_action(buffer);
    settle_viewport();
    require(gtk_text_view_get_wrap_mode(view) == (balanced ? GTK_WRAP_WORD_CHAR : GTK_WRAP_WORD),
            "GTK did not apply the deferred wrap mode after the commit");
    check_text(editor, "!仮head\r\n" + tail);
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "GTK composition Undo was unavailable");
    check_text(editor, before);
    GtkTextIter first, last;
    require(gtk_text_buffer_get_selection_bounds(buffer, &first, &last), "GTK Undo lost its original selection");
    const std::unique_ptr<char, decltype(&g_free)> selected(gtk_text_iter_get_text(&first, &last), g_free);
    require(std::string_view(selected.get()) == "😀", "GTK Undo restored a different source selection");
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr), "GTK composition Redo was unavailable");
    check_text(editor, "!仮head\r\n" + tail);
    std::cout << "Verified GTK composition signal replay, deferred layout, and exact CRLF commit, Undo and Redo\n";
}

void check_large_input(GtkWindow *window) {
    std::string prefix, payload, authored;
    for (int n = 0; n < 3'000; ++n) {
        prefix += "Authored café 🐝\r\n";
        payload += "large input 😀\n";
        authored += "large input 😀\r\n";
    }
    const auto source = prefix + "TAILsuffix\r\n";
    auto *editor = mount(window, source);
    auto *buffer = native(editor);
    HickEditorRange line{};
    require(hick_editor_line_utf16(editor_snapshot(editor), 3'000, &line) == HICK_EDITOR_OK &&
            editor_reveal(editor, line.start), "Could not reveal the distant GTK input target");
    GtkTextIter anchor;
    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_insert(buffer));
    auto caret = anchor;
    require(gtk_text_iter_forward_chars(&caret, 4), "Could not select the target tail");
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    glong largest = 0;
    const auto observer = g_signal_connect(buffer, "insert-text", G_CALLBACK(+[](GtkTextBuffer *, GtkTextIter *,
                                                                                const char *text, int length, gpointer data) {
        auto &largest = *static_cast<glong *>(data);
        largest = std::max(largest, g_utf8_strlen(text, length));
    }), &largest);
    auto *view = editor_text_view(editor);
    g_signal_emit_by_name(view, "insert-at-cursor", payload.c_str());
    g_signal_handler_disconnect(buffer, observer);
    check_text(editor, prefix + "TAIL" + authored + "suffix\r\n");
    require(largest <= 32'768 && gtk_text_buffer_get_char_count(buffer) <= 32'768,
            "The oversized insertion entered the GTK text buffer");
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    auto end = caret;
    gtk_text_iter_forward_to_line_end(&end);
    const std::unique_ptr<char, decltype(&g_free)> suffix(gtk_text_iter_get_text(&caret, &end), g_free);
    require(std::string_view(suffix.get()) == "suffix", "The GTK caret missed the inserted text's end");
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "GTK Undo was unavailable");
    check_text(editor, source);
    require(gtk_text_buffer_get_selection_bounds(buffer, &anchor, &caret), "Undo did not restore the selection");
    const std::unique_ptr<char, decltype(&g_free)> selected(gtk_text_iter_get_text(&anchor, &caret), g_free);
    require(std::string_view(selected.get()) == "TAIL" && editor_text_view(editor) == view,
            "Undo changed the selection or replaced the widget");
    std::cout << "Verified oversized GTK insertion, bounded native text, exact source, and Undo\n";
}

void check_native_wrap(GtkWindow *window) {
    std::string source = "😀 ";
    for (int word = 0; word < 90; ++word)
        source += "wrap ";
    source += "\r\nnext line\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    settle_viewport();
    GtkTextIter first, next;
    gtk_text_buffer_get_start_iter(buffer, &first);
    next = first;
    require(gtk_text_view_forward_display_line(view, &next) && gtk_text_iter_get_line(&next) == 1,
            "The default GTK view should advance by a logical line");
    gtk_text_buffer_get_iter_at_offset(buffer, &next, 3);
    gtk_text_buffer_select_range(buffer, &first, &next);
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    settle_viewport();
    gtk_text_buffer_get_iter_at_mark(buffer, &next, gtk_text_buffer_get_selection_bound(buffer));
    require(gtk_text_iter_get_offset(&next) == 3, "Changing wrap mode lost the selection");
    next = first;
    require(gtk_text_view_forward_display_line(view, &next) && gtk_text_iter_get_line(&next) == 0,
            "GTK did not create a wrapped display line within the source line");
    gtk_text_buffer_place_cursor(buffer, &first);
    g_signal_emit_by_name(view, "move-cursor", GTK_MOVEMENT_DISPLAY_LINES, 1, FALSE);
    gtk_text_buffer_get_iter_at_mark(buffer, &next, gtk_text_buffer_get_insert(buffer));
    require(gtk_text_iter_get_line(&next) == 0 && gtk_text_iter_get_offset(&next) > 0,
            "Native cursor movement did not follow the wrapped display line");
    check_text(editor, source);
    require(gtk_text_buffer_get_line_count(buffer) == 3, "Soft wrapping inserted native newlines");
    const auto byte = gtk_text_iter_get_line_index(&next);
    g_signal_emit_by_name(view, "insert-at-cursor", "!");
    auto edited = source;
    edited.insert(byte, "!");
    check_text(editor, edited);
    gtk_text_buffer_get_iter_at_mark(buffer, &next, gtk_text_buffer_get_insert(buffer));
    const auto caret = gtk_text_iter_get_offset(&next);
    editor_set_native_wrap(editor, GTK_WRAP_NONE);
    settle_viewport();
    gtk_text_buffer_get_iter_at_mark(buffer, &next, gtk_text_buffer_get_insert(buffer));
    require(gtk_text_iter_get_offset(&next) == caret, "Toggling wrap lost the caret");
    check_text(editor, edited);
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    check_text(editor, source);
}

void check_wrapped_window_edges(GtkWindow *window) {
    std::string source;
    for (int index = 0; index < 6'000; ++index) {
        source += "word" + std::to_string(100'000 + index) + " ";
        if (index % 128 == 0)
            source += "café 🐝 ";
    }
    source += "tail marker\r\nFollowing row.\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    auto *vertical = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    settle_viewport();
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 3);
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 9);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);

    const auto mounted = [&] {
        GtkTextIter first, last;
        gtk_text_buffer_get_bounds(buffer, &first, &last);
        const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_iter_get_text(&first, &last), g_free);
        glong length = 0;
        const std::unique_ptr<gunichar2, decltype(&g_free)> units(
            g_utf8_to_utf16(text.get(), -1, nullptr, &length, nullptr), g_free);
        require(units && length <= 32'768, "A wrapped slice exceeded the GTK UTF-16 buffer limit");
        return std::string(text.get());
    };
    for (int step = 0; step < 12 && !mounted().ends_with("Following row.\n"); ++step) {
        const auto before = mounted();
        gtk_adjustment_set_value(vertical, gtk_adjustment_get_upper(vertical) - gtk_adjustment_get_page_size(vertical));
        settle_viewport();
        const auto after = mounted();
        require(after != before, "GTK scrolling stopped at a clipped wrapped line's bottom edge");
        require(after.find(before.substr(before.size() - 128)) != std::string::npos,
                "A forward wrapped scroll left a gap between native slices");
    }
    require(mounted().ends_with("tail marker\nFollowing row.\n"), "GTK scrolling did not reach the authored tail");
    for (int step = 0; step < 12 && !mounted().starts_with("word100000"); ++step) {
        const auto before = mounted();
        gtk_adjustment_set_value(vertical, 0);
        settle_viewport();
        const auto after = mounted();
        require(after != before, "GTK scrolling stopped at a clipped wrapped line's top edge");
        require(after.find(before.substr(0, 128)) != std::string::npos,
                "A backward wrapped scroll left a gap between native slices");
    }
    require(mounted().starts_with("word100000"), "GTK scrolling did not reach the authored head");
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
    require(gtk_text_iter_get_offset(&caret) == 3 && gtk_text_iter_get_offset(&anchor) == 9,
            "GTK wrapped scrolling lost the parked directed selection");
    check_text(editor, source);
    std::cout << "GTK scrolled both ways across bounded slices of one wrapped line\n";
}

void check_wrap_reading_position(GtkWindow *window, bool balanced = false) {
    std::string source = "😀 ";
    for (int i = 0; i < 900; ++i)
        source += "word" + std::to_string(i) + " ";
    source += "\r\nFollowing row.\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    editor_set_native_wrap(editor, GTK_WRAP_WORD);
    settle_viewport();

    GtkTextIter caret, bound, seek;
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 3);
    gtk_text_buffer_get_iter_at_offset(buffer, &bound, 9);
    gtk_text_buffer_select_range(buffer, &caret, &bound);
    gtk_text_buffer_get_iter_at_offset(buffer, &seek, 3200);
    GdkRectangle rect;
    gtk_text_view_get_iter_location(view, &seek, &rect);
    auto *vertical = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
    gtk_adjustment_set_value(vertical, rect.y + 3);
    settle_viewport();

    struct ReadingRow { int first, end, inset; };
    const auto top_row = [&] {
        GdkRectangle visible, glyph;
        GtkTextIter start;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &start, 0, visible.y);
        if (!gtk_text_view_starts_display_line(view, &start))
            gtk_text_view_backward_display_line_start(view, &start);
        gtk_text_view_get_iter_location(view, &start, &glyph);
        auto end = start;
        gtk_text_view_forward_display_line(view, &end);
        return ReadingRow{gtk_text_iter_get_offset(&start), gtk_text_iter_get_offset(&end), visible.y - glyph.y};
    };
    const auto before_mode = top_row();
    require(before_mode.first > 1000 && before_mode.inset == 3,
            "The GTK fixture did not scroll three pixels into a continuation");
    if (balanced) editor_set_prose_wrap(editor, true);
    else editor_set_native_wrap(editor, GTK_WRAP_CHAR);
    settle_viewport();
    const auto verify_top = [&](ReadingRow before, const char *message) {
        const auto after = top_row();
        if (before.first < after.first || before.first >= after.end)
            std::cerr << "GTK reading position " << before.first << " moved outside [" << after.first
                      << ", " << after.end << ")\n";
        require(before.first >= after.first && before.first < after.end, message);
        require(after.inset == before.inset, "GTK reflow lost the pixel inset within the first row");
    };
    verify_top(before_mode, "GTK wrap mode lost the top source position");
    const auto before_resize = top_row();
    const auto old_width = gtk_widget_get_width(GTK_WIDGET(view));
    gtk_window_set_default_size(window, 360, 216);
    settle_viewport();
    require(gtk_widget_get_width(GTK_WIDGET(view)) < old_width, "The GTK fixture did not resize");
    verify_top(before_resize, "GTK resize lost the top source position");
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    gtk_text_buffer_get_iter_at_mark(buffer, &bound, gtk_text_buffer_get_selection_bound(buffer));
    require(gtk_text_iter_get_offset(&caret) == 3 && gtk_text_iter_get_offset(&bound) == 9,
            "GTK wrap mode changed the offscreen selection");
    check_text(editor, source);
    std::cout << "Verified GTK wrap mode and width preserve the visual reading position and directed selection\n";
}

#ifdef HICK_EDITOR_GTK_MARKDOWN
GtkPopover *table_preview(GtkTextView *view) {
    for (auto *child = gtk_widget_get_first_child(GTK_WIDGET(view)); child;
         child = gtk_widget_get_next_sibling(child)) {
        if (GTK_IS_POPOVER(child))
            return GTK_POPOVER(child);
    }
    return nullptr;
}

std::string_view table_cell_text(GtkWidget *cell) {
    require(cell, "The mounted GTK grid is missing a cell");
    if (GTK_IS_EDITABLE(cell))
        return gtk_editable_get_text(GTK_EDITABLE(cell));
    return gtk_label_get_text(GTK_LABEL(cell));
}

GtkGrid *visible_table_grid(GtkTextView *view) {
    auto *popover = table_preview(view);
    if (!popover || !gtk_widget_get_mapped(GTK_WIDGET(popover)))
        return nullptr;
    auto *scroll = gtk_popover_get_child(popover);
    if (!GTK_IS_SCROLLED_WINDOW(scroll))
        return nullptr;
    auto *child = gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(scroll));
    if (GTK_IS_VIEWPORT(child))
        child = gtk_viewport_get_child(GTK_VIEWPORT(child));
    return GTK_IS_GRID(child) ? GTK_GRID(child) : nullptr;
}

GtkGrid *expect_table(GtkWidget *editor, const char *heading, const char *value = "😀") {
    const auto limit = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    bool opened = false;
    do {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        opened = editor_show_table_preview(editor);
        if (!opened)
            g_usleep(4000);
    } while (!opened && g_get_monotonic_time() < limit);
    require(opened, "GTK table index did not publish a preview");
    auto *grid = visible_table_grid(editor_text_view(editor));
    require(grid, "GTK grid was not mounted in a visible popover");
    require(table_cell_text(gtk_grid_get_child_at(grid, 0, 0)) == heading &&
            table_cell_text(gtk_grid_get_child_at(grid, 1, 1)) == value,
            "Mounted table lost header or Unicode cell text");
    return grid;
}

void check_tables(GtkWindow *window) {
    const std::string source = "| Item | 🧪 Value |\r\n| --- | --- |\r\n| **sample** | 😀 |\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    require(!editor_show_table_preview(editor), "A preview opened before Markdown was enabled");
    require(editor_enable_table_preview(editor, true), "Could not enable Markdown table previews");
    auto *grid = expect_table(editor, "Item");
    auto *open_table = table_preview(view);
    require(editor_set_equation_renderer(editor, [](std::string_view, bool) { return gtk_label_new("math"); }) &&
            table_preview(view) == open_table, "Enabling equations closed the open table");
    require(editor_set_equation_renderer(editor, {}) && table_preview(view) == open_table,
            "Disabling equations closed the open table");
    require(GTK_IS_LABEL(gtk_grid_get_child_at(grid, 0, 1)), "Markup-bearing cell was editable");
    auto *entry = gtk_grid_get_child_at(grid, 1, 1);
    require(GTK_IS_ENTRY(entry), "Literal cell did not mount a GTK entry");
    gtk_editable_set_text(GTK_EDITABLE(entry), "one|two");
    g_signal_emit_by_name(entry, "activate");
    check_text(editor, source);
    require(table_preview(view), "Refusing table syntax closed the entry");
    gtk_editable_set_text(GTK_EDITABLE(entry), "π 42");
    g_signal_emit_by_name(entry, "activate");
    auto changed = source;
    changed.replace(changed.find("😀"), std::string_view("😀").size(), "π 42");
    check_text(editor, changed);
    require(!table_preview(view), "The committed grid stayed open on a stale revision");
    expect_table(editor, "Item", "π 42");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    grid = expect_table(editor, "Item");
    check_text(editor, source);

    auto *old_popover = table_preview(view);
    auto *old_entry = gtk_grid_get_child_at(grid, 0, 0);
    g_object_ref(old_popover);
    g_object_ref(old_entry);
    GtkTextIter header;
    gtk_text_buffer_get_iter_at_offset(native(editor), &header, 2);
    gtk_text_buffer_insert(native(editor), &header, "New ", 4);
    require(!table_preview(view) && !editor_show_table_preview(editor), "A stale table survived a source edit");
    gtk_editable_set_text(GTK_EDITABLE(old_entry), "Stale");
    g_signal_emit_by_name(old_entry, "activate");
    auto newer = source;
    newer.insert(2, "New ");
    check_text(editor, newer);
    g_object_unref(old_entry);
    g_object_unref(old_popover);
    expect_table(editor, "New Item");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    expect_table(editor, "Item");
    check_text(editor, source);
    gtk_text_view_set_editable(view, FALSE);
    grid = expect_table(editor, "Item");
    require(GTK_IS_LABEL(gtk_grid_get_child_at(grid, 1, 1)), "Read-only source mounted an editable grid cell");
    require(editor_enable_table_preview(editor, false) && !table_preview(view),
            "Disabling Markdown kept the preview mounted");
}

void expect_equation(GtkWidget *editor) {
    const auto limit = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    do {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        if (editor_show_equation_preview(editor))
            return;
        g_usleep(4000);
    } while (g_get_monotonic_time() < limit);
    throw std::runtime_error("GTK math index did not publish the equation at the caret");
}

size_t authored_offset(const std::string &source, std::string_view target) {
    const auto byte = source.find(target);
    require(byte != std::string::npos, "The equation fixture is missing its lookup text");
    size_t offset = 0;
    for (const char *at = source.data(); at < source.data() + byte; at = g_utf8_next_char(at))
        offset += g_utf8_get_char(at) > 0xffff ? 2 : 1;
    return offset;
}

void check_equations(GtkWindow *window) {
    const std::string source = "😀 $x^2$ and $y^3$.\r\n\r\n$$\r\nz^4\r\n$$\r\n"
                               "\r\n```txt\r\n$skip$\r\n```\r\n"
                               "\r\n| Item | Value |\r\n| --- | --- |\r\n| sample | 😀 |\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    require(!editor_show_equation_preview(editor), "Opened equation preview without a renderer");
    bool last_inline = false;
    std::string last_tex;
    require(editor_set_equation_renderer(editor, [&](std::string_view tex, bool inline_math) {
        last_inline = inline_math;
        last_tex = tex;
        auto *label = GTK_LABEL(gtk_label_new(nullptr));
        const char *markup = tex == "x^2" ? "x<sup>2</sup>" :
                             tex == "y^3" ? "y<sup>3</sup>" : "z<sup>4</sup>";
        gtk_label_set_markup(label, markup);
        return GTK_WIDGET(label);
    }), "Could not install the GTK equation renderer");
    require(editor_reveal(editor, authored_offset(source, "x^2")), "Could not reveal the first formula");
    expect_equation(editor);
    auto *popover = table_preview(view);
    require(popover && std::string_view(gtk_label_get_label(GTK_LABEL(gtk_popover_get_child(popover)))) ==
                         "x<sup>2</sup>" && last_tex == "x^2" && last_inline,
            "GTK did not mount the renderer for the first inline formula");
    require(editor_reveal(editor, authored_offset(source, "y^3")), "Could not reveal the second formula");
    settle_viewport();
    gtk_widget_activate_action(GTK_WIDGET(view), "rich.preview-equation", nullptr);
    require(last_tex == "y^3" && last_inline && table_preview(view), "GTK selected the wrong inline formula");
    require(editor_reveal(editor, authored_offset(source, "z^4")), "Could not reveal the display formula");
    settle_viewport();
    require(editor_show_equation_preview(editor) && last_tex == "z^4" && !last_inline,
            "GTK did not recognize a display formula");
    require(editor_reveal(editor, authored_offset(source, "$skip$")), "Could not reveal the fence");
    settle_viewport();
    require(!editor_show_equation_preview(editor) && !table_preview(view),
            "GTK treated fenced text as an equation");
    require(editor_enable_table_preview(editor, true), "Could not enable tables alongside equations");
    require(editor_reveal(editor, authored_offset(source, "Item")), "Could not reveal the table");
    expect_table(editor, "Item");
    require(editor_reveal(editor, authored_offset(source, "x^2")), "Could not revisit the first formula");
    require(editor_set_equation_renderer(editor, [editor](std::string_view, bool) {
        editor_reveal(editor, 0);
        return gtk_label_new("old render");
    }), "Could not change the GTK equation renderer");
    require(!editor_show_equation_preview(editor) && !table_preview(view),
            "GTK mounted an equation after the renderer moved the caret");
    check_text(editor, source);
    require(editor_set_equation_renderer(editor, {}), "Could not clear the equation renderer");
}

void check_dense_wrapped_equations(GtkWindow *window) {
    std::string source = "😀 First $early^2$ ";
    for (size_t i = 0; i < 800; ++i)
        source += "$x$ word ";
    source += "then $late^3$ after.\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    size_t requests = 0;
    std::string last_tex;
    require(editor_set_equation_renderer(editor, [&](std::string_view tex, bool inlined) {
        require(inlined, "A wrapped inline equation looked like a display block");
        ++requests;
        last_tex = tex;
        return gtk_label_new(last_tex.c_str());
    }), "Could not register the wrapped equation renderer");
    const auto early = authored_offset(source, "early^2");
    const auto late = authored_offset(source, "late^3");
    require(editor_reveal(editor, early), "Could not reveal the first wrapped formula");
    expect_equation(editor);
    require(last_tex == "early^2" && requests == 1, "GTK chose the wrong first wrapped formula");
    require(editor_reveal(editor, late), "Could not reveal the final wrapped formula");
    settle_viewport();
    require(editor_show_equation_preview(editor) && last_tex == "late^3" && requests == 2,
            "GTK did not open just the formula at the caret on the distant continuation");
    require(editor_reveal(editor, late + std::string_view("late^3$").size()), "Could not leave the formula");
    settle_viewport();
    require(!editor_show_equation_preview(editor) && requests == 2,
            "The first source unit after the formula still opened its preview");
    check_text(editor, source);
    require(editor_set_equation_renderer(editor, {}), "Could not clear the wrapped equation renderer");
}

void check_mathjax(GtkWindow *window, const char *node, const char *helper) {
    const std::string source = "Math $\\frac{a}{b}+\\sqrt{c}$.\n\n$$\n\\unknowncommand\n$$\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    require(editor_set_equation_renderer(editor, mathjax_renderer(node, helper)), "Could not install MathJax");
    require(editor_reveal(editor, authored_offset(source, "\\frac")), "Could not reveal the fraction");
    expect_equation(editor);
    auto *popover = table_preview(view);
    require(popover, "MathJax did not open a GTK popover");
    auto *contents = gtk_popover_get_child(popover);
    auto *picture = GTK_PICTURE(gtk_widget_get_first_child(contents));
    const auto limit = g_get_monotonic_time() + 6 * G_TIME_SPAN_SECOND;
    while (!gtk_picture_get_paintable(picture) && g_get_monotonic_time() < limit) {
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    require(GDK_IS_TEXTURE(gtk_picture_get_paintable(picture)), "MathJax did not produce a GTK texture");
    auto *texture = GDK_TEXTURE(gtk_picture_get_paintable(picture));
    const auto width = gdk_texture_get_width(texture);
    const auto height = gdk_texture_get_height(texture);
    require(width > 10 && height > 10 && width <= 640 && height <= 240, "Invalid rendered formula size");
    std::vector<uint8_t> pixels(width * height * 4);
    gdk_texture_download(texture, pixels.data(), width * 4);
    require(std::find_if(pixels.begin(), pixels.end(), [](uint8_t value) { return value < 100; }) != pixels.end(),
            "MathJax texture contained no dark glyph pixels");

    require(editor_reveal(editor, authored_offset(source, "\\unknowncommand")), "Could not reveal invalid TeX");
    expect_equation(editor);
    contents = gtk_popover_get_child(table_preview(view));
    auto *message = GTK_LABEL(gtk_widget_get_last_child(contents));
    const auto error_limit = g_get_monotonic_time() + 6 * G_TIME_SPAN_SECOND;
    while (std::string_view(gtk_label_get_text(message)) == "Rendering equation…" &&
           g_get_monotonic_time() < error_limit) {
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    require(std::string_view(gtk_label_get_text(message)) == "Equation preview unavailable",
            "Invalid TeX did not produce a recoverable preview failure");
    check_text(editor, source);
}
#endif

#ifdef HICK_EDITOR_GTK_COLLABORATION
bool peer_highlight_at(GtkTextView *view, int at) {
    GtkTextIter iter;
    gtk_text_buffer_get_iter_at_offset(gtk_text_view_get_buffer(view), &iter, at);
    auto *tags = gtk_text_iter_get_tags(&iter);
    bool styled = false;
    for (auto *item = tags; item; item = item->next) {
        GdkRGBA *color = nullptr;
        g_object_get(item->data, "background-rgba", &color, nullptr);
        styled = styled || (color && color->red == 1 && color->green == 0 &&
                            color->blue == 1 && color->alpha == 0.25);
        if (color)
            gdk_rgba_free(color);
    }
    g_slist_free(tags);
    return styled;
}

bool rendered_peer_color(GtkWindow *window, GtkTextView *view, bool highlight = false) {
    settle_viewport();
    const auto pixels = capture_text_view(window, view);
    for (size_t index = 0; index + 3 < pixels.size(); index += 4) {
        const auto green = pixels[index + 1];
        const bool caret = green < 12 && pixels[index] > 240 && pixels[index + 2] > 240;
        const bool tint = green >= 20 && pixels[index] > green + 30 && pixels[index + 2] > green + 30;
        if (pixels[index + 3] > 240 && (highlight ? tint : caret))
            return true;
    }
    return false;
}

void check_collaboration(GtkWindow *first_window) {
    auto *second_window = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(second_window, 800, 500);
    auto *first = mount_widget(first_window, create_collaborative_editor(31));
    auto *second = mount_widget(second_window, create_collaborative_editor(32));
    const std::string source = "a😀b\r\nsecond\r\n";
    const std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)> seed(
        hick_editor_replica_open(30), hick_editor_replica_close);
    const std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)> empty(
        hick_editor_replica_snapshot(seed.get()), hick_editor_release);
    const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> seeded(
        hick_editor_replica_replace(seed.get(), empty.get(), 0, 0,
            reinterpret_cast<const uint8_t *>(source.data()), source.size()), hick_editor_blob_close);
    require(bool(seeded), "The collaborative seed was refused");
    const std::span<const uint8_t> packet(hick_editor_blob_data(seeded.get()), hick_editor_blob_len(seeded.get()));
    require(editor_apply_update(first, packet) == ReplicaUpdate::Applied &&
            editor_apply_update(second, packet) == ReplicaUpdate::Applied, "GTK could not apply the room seed");
    const auto first_base = editor_state_vector(first).value();
    const auto second_base = editor_state_vector(second).value();
    check_text(first, source);
    check_text(second, source);
    std::vector<std::vector<uint8_t>> first_packets, second_packets, first_carets, second_carets;
    std::vector<RelativeSelection> second_selections;
    require(editor_on_local_update(first, [&](auto packet) { first_packets.push_back(std::move(packet)); }) &&
            editor_on_local_update(second, [&](auto packet) { second_packets.push_back(std::move(packet)); }),
            "Could not subscribe to GTK replica updates");
    require(editor_on_local_caret(first, [&](auto anchor) { first_carets.push_back(std::move(anchor)); }) &&
            editor_on_local_caret(second, [&](auto anchor) { second_carets.push_back(std::move(anchor)); }),
            "Could not subscribe to GTK caret updates");
    require(editor_on_local_selection(second, [&](auto range) { second_selections.push_back(std::move(range)); }),
            "Could not subscribe to GTK selection updates");

    require(editor_reveal(first, 0), "Could not reveal the first replica's insertion");
    g_signal_emit_by_name(editor_text_view(first), "insert-at-cursor", "X");
    require(editor_reveal(first, 0), "Could not anchor the caret on the new character");
    require(editor_reveal(second, 12), "Could not reveal the second replica's insertion");
    g_signal_emit_by_name(editor_text_view(second), "insert-at-cursor", "Y");
    require(editor_reveal(second, 1), "Could not reveal the second replica's emoji");
    auto *buffer = native(second);
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 2);
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 1);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    require(first_packets.empty() && second_packets.empty(), "A replica callback re-entered the native edit");
    settle_viewport();
    require(first_packets.size() == 1 && second_packets.size() == 1,
            "Each native edit must emit one local packet");
    require(first_carets.size() == 1 && second_carets.size() == 1,
            "Native movement did not coalesce into the latest caret update");
    require(second_selections.size() == 1, "Native marks did not coalesce into one directed selection");
    const GdkRGBA magenta{1, 0, 1, 1};
    require(editor_set_peer_caret(second, 31, first_carets.front(), magenta) &&
            !editor_peer_caret(second, 31), "A caret became visible before its source history arrived");
    require(!rendered_peer_color(second_window, editor_text_view(second)), "GTK painted an unresolved caret");
    require(editor_set_peer_caret(first, 32, second_carets.front(), magenta) &&
            editor_peer_caret(first, 32) == 2, "A peer caret did not follow the prepended character");
    require(editor_set_peer_selection(first, 32, second_selections.front(), magenta),
            "GTK refused the peer selection");
    const auto selected = editor_peer_selection(first, 32);
    auto *first_view = editor_text_view(first);
    require(selected && selected->anchor == 4 && selected->caret == 2 &&
            peer_highlight_at(first_view, 2) && !peer_highlight_at(first_view, 1) && !peer_highlight_at(first_view, 3),
            "GTK did not highlight just the reversed Unicode selection");
    const auto &from_first = first_packets.front();
    const auto &from_second = second_packets.front();
    require(editor_update_since(first, second_base).has_value() && editor_update_since(second, first_base).has_value(),
            "A reconnect diff was unavailable");
    gtk_text_buffer_begin_user_action(buffer);
    require(editor_apply_update(second, from_first) == ReplicaUpdate::Busy, "GTK applied a packet inside a user action");
    gtk_text_buffer_end_user_action(buffer);
    require(editor_apply_update(second, from_first) == ReplicaUpdate::Applied &&
            editor_apply_update(first, from_second) == ReplicaUpdate::Applied, "GTK replicas did not exchange edits");
    const std::string converged = "Xa😀b\r\nsecondY\r\n";
    check_text(first, converged);
    check_text(second, converged);
    require(editor_peer_caret(second, 31) == 0 && rendered_peer_color(second_window, editor_text_view(second)),
            "GTK did not draw the peer caret when its source history arrived");
    require(editor_set_peer_caret(second, 31, {}, magenta) && !editor_peer_caret(second, 31) &&
            !rendered_peer_color(second_window, editor_text_view(second)), "A departed actor's caret stayed visible");
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
    require(gtk_text_iter_get_offset(&caret) == 2 && gtk_text_iter_get_offset(&anchor) == 3,
            "A remote insertion moved the reversed selection off its original emoji");

    const auto before_refused = editor_update_since(second, {}).value();
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
    const std::string oversized(32769, 'x');
    gtk_text_buffer_insert_at_cursor(buffer, oversized.data(), oversized.size());
    gtk_text_buffer_end_user_action(buffer);
    check_text(second, converged);
    require(editor_update_since(second, {}).value() == before_refused,
            "A refused native action published a partial CRDT transaction");

    const auto before_undo = editor_state_vector(second).value();
    gtk_widget_activate_action(GTK_WIDGET(editor_text_view(first)), "text.undo", nullptr);
    require(editor_apply_update(second, editor_update_since(first, before_undo).value()) == ReplicaUpdate::Applied,
            "The peer did not receive collaborative undo");
    check_text(first, "a😀b\r\nsecondY\r\n");
    check_text(second, "a😀b\r\nsecondY\r\n");
    require(editor_peer_caret(first, 32) == 1, "Undo did not keep a remote caret on the original text");
    require(peer_highlight_at(first_view, 1) && !peer_highlight_at(first_view, 2),
            "Undo did not keep the remote highlight on the original text");
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 2);
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 1);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
    check_text(second, "a😀b\r\nsecondY\r\n");
    gtk_text_buffer_insert_at_cursor(buffer, "ψ", -1);
    gtk_text_buffer_end_user_action(buffer);
    check_text(second, "aψb\r\nsecondY\r\n");
    settle_viewport();
    require(second_packets.size() == 2 && editor_apply_update(first, second_packets.back()) == ReplicaUpdate::Applied,
            "A grouped selection replacement did not emit one packet");
    check_text(first, "aψb\r\nsecondY\r\n");
    gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.undo", nullptr);
    settle_viewport();
    require(second_packets.size() == 3 && editor_apply_update(first, second_packets.back()) == ReplicaUpdate::Applied,
            "Grouped collaborative undo was not delivered");
    check_text(first, "a😀b\r\nsecondY\r\n");
    check_text(second, "a😀b\r\nsecondY\r\n");
    require(editor_reveal(second, 1), "Could not return the peer caret to the first line");
    settle_viewport();
    require(editor_set_peer_caret(first, 32, second_carets.back(), magenta) &&
            editor_peer_caret(first, 32) == 1, "The updated remote caret did not resolve");
    std::string tail;
    for (int row = 0; row < 1100; ++row)
        tail += "tail\n";
    require(editor_reveal(first, hick_editor_utf16_length(editor_snapshot(first))), "Could not reveal the room tail");
    g_signal_emit_by_name(editor_text_view(first), "insert-at-cursor", tail.c_str());
    check_text(first, "a😀b\r\nsecondY\r\n" + tail);
    gtk_window_present(first_window);
    gtk_adjustment_set_value(editor_source_rows(first), 1000);
    require(editor_peer_caret(first, 32) == 1 && !rendered_peer_color(first_window, editor_text_view(first)),
            "An offscreen peer caret leaked into the current source window");
    gtk_adjustment_set_value(editor_source_rows(first), 0);
    require(rendered_peer_color(first_window, editor_text_view(first)),
            "The peer caret did not reappear when its source window returned");
    const auto tail_update = editor_update_since(first, editor_state_vector(second).value()).value();
    require(editor_apply_update(second, tail_update) == ReplicaUpdate::Applied, "Could not share the expanded room");
    g_signal_emit_by_name(editor_text_view(second), "select-all", TRUE);
    settle_viewport();
    require(editor_set_peer_selection(first, 32, second_selections.back(), magenta),
            "GTK refused a cross-window selection");
    gtk_adjustment_set_value(editor_source_rows(first), 1000);
    settle_viewport();
    require(peer_highlight_at(first_view, 1), "The portion of the remote selection in the tail was not highlighted");
    require(rendered_peer_color(first_window, first_view, true), "GTK painted no pixels for the peer selection");
    require(editor_set_peer_caret(first, 32, {}, magenta) && !peer_highlight_at(first_view, 1),
            "A departing peer's selection highlight stayed in the buffer");
    require(!rendered_peer_color(first_window, first_view, true), "A departed actor's tint remained visible");
    check_text(first, "a😀b\r\nsecondY\r\n" + tail);
    editor_on_local_update(first, {});
    editor_on_local_update(second, {});
    editor_on_local_caret(first, {});
    editor_on_local_caret(second, {});
    editor_on_local_selection(second, {});
    require(editor_reveal(first, 4) && editor_reveal(second, 1), "Could not reveal the Unicode replacement");
    GtkTextIter reading, emoji, after_emoji;
    gtk_text_buffer_get_iter_at_offset(native(first), &reading, 3);
    auto *reading_mark = gtk_text_buffer_create_mark(native(first), nullptr, &reading, TRUE);
    gtk_text_buffer_get_iter_at_offset(native(second), &emoji, 1);
    gtk_text_buffer_get_iter_at_offset(native(second), &after_emoji, 2);
    gtk_text_buffer_select_range(native(second), &after_emoji, &emoji);
    gtk_text_buffer_begin_user_action(native(second));
    gtk_text_buffer_delete_selection(native(second), TRUE, TRUE);
    gtk_text_buffer_insert_at_cursor(native(second), "😃", -1);
    gtk_text_buffer_end_user_action(native(second));
    const auto replacement = editor_update_since(second, editor_state_vector(first).value()).value();
    require(editor_apply_update(first, replacement) == ReplicaUpdate::Applied, "Could not merge the remote emoji");
    check_text(first, "a😃b\r\nsecondY\r\n" + tail);
    check_text(second, "a😃b\r\nsecondY\r\n" + tail);
    gtk_text_buffer_get_iter_at_mark(native(first), &reading, reading_mark);
    require(gtk_text_iter_get_offset(&reading) == 3, "A remote emoji replacement discarded an unchanged native mark");
    gtk_window_destroy(second_window);
    std::cout << "GTK replicas retained native marks through a scalar-safe remote emoji replacement\n";
}
#endif

#ifdef HICK_EDITOR_GTK_ROOMS
void await_peer_selection(GtkWidget *editor, uint32_t actor, std::optional<SourceSelection> expected,
                          std::source_location at = std::source_location::current()) {
    const auto limit = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < limit) {
        const auto actual = editor_peer_selection(editor, actor);
        if (expected ? actual && actual->anchor == expected->anchor && actual->caret == expected->caret
                     : !editor_peer_caret(editor, actor))
            return;
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    const auto actual = editor_peer_selection(editor, actor);
    std::cerr << "Actor " << actor << " selection: expected ";
    if (expected) std::cerr << expected->anchor << ':' << expected->caret;
    else std::cerr << "absent";
    std::cerr << ", got ";
    if (actual) std::cerr << actual->anchor << ':' << actual->caret;
    else std::cerr << "absent";
    throw std::runtime_error("; remote room selection timed out at replay line " + std::to_string(at.line()));
}

void select_emoji(GtkWidget *editor, int at) {
    auto *buffer = native(editor);
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, at + 1);
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, at);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
}

void await_room(GtkWidget *first, GtkWidget *second) {
    const auto limit = g_get_monotonic_time() + 12 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < limit) {
        const auto a = editor_room_state(first), b = editor_room_state(second);
        if (a == RoomState::Synced && b == RoomState::Synced)
            return;
        require(a != RoomState::Failed && b != RoomState::Failed, "The WebSocket room rejected a replica");
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    throw std::runtime_error("GTK room did not synchronize before the deadline");
}

void room_marker(const std::filesystem::path &directory, const char *name) {
    std::ofstream marker(directory / name);
    require(bool(marker), "Could not signal the room replay driver");
}

void await_offline(GtkWidget *editor) {
    const auto limit = g_get_monotonic_time() + 30 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < limit) {
        const auto state = editor_room_state(editor);
        if (state == RoomState::Offline)
            return;
        require(state != RoomState::Failed, "Unexpected terminal failure during WebSocket recovery");
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    throw std::runtime_error("GTK did not detect the interrupted WebSocket");
}

void check_live_room(const char *endpoint, const char *proxied = nullptr,
                     const std::filesystem::path &markers = {}) {
    auto *a_window = GTK_WINDOW(gtk_window_new());
    auto *b_window = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(a_window, 800, 500);
    gtk_window_set_default_size(b_window, 800, 500);
    auto *first = mount_widget(a_window, create_collaborative_editor(10001));
    auto *second = mount_widget(b_window, create_collaborative_editor(10002));
    require(editor_join_room(first, proxied ? proxied : endpoint) && editor_join_room(second, endpoint),
            "Could not join the GTK WebSocket room");
    require(!gtk_text_view_get_editable(editor_text_view(first)), "GTK permitted an edit before room admission");
    await_room(first, second);
    const std::string source = "one 😀\r\nsecond line\r\n";
    check_text(first, source);
    check_text(second, source);
    select_emoji(first, 4);
    await_peer_selection(second, 10001, SourceSelection{6, 4});
    if (proxied) {
        room_marker(markers, "cut-socket");
        await_offline(first);
    } else {
        editor_suspend_room(first);
        await_peer_selection(second, 10001, std::nullopt);
    }
    require(editor_room_state(first) == RoomState::Offline &&
            gtk_text_view_get_editable(editor_text_view(first)), "An admitted replica could not edit offline");
    require(editor_reveal(first, 0), "Could not reveal the offline insertion");
    g_signal_emit_by_name(editor_text_view(first), "insert-at-cursor", "Offline ");
    finish_native_gesture(first);
    select_emoji(first, 12);
    require(gtk_text_buffer_get_has_selection(native(first)), "The offline emoji selection was not installed");
    GtkTextIter tracked;
    gtk_text_buffer_get_iter_at_mark(native(first), &tracked, gtk_text_buffer_get_insert(native(first)));
    auto *reading_mark = gtk_text_buffer_create_mark(native(first), nullptr, &tracked, TRUE);
    const auto reading_offset = [&] {
        GtkTextIter at;
        gtk_text_buffer_get_iter_at_mark(native(first), &at, reading_mark);
        return gtk_text_iter_get_offset(&at);
    };
    gtk_text_buffer_begin_user_action(native(first));
    require(!editor_request_room_close(first), "Room close interrupted a native edit group");
    gtk_text_buffer_end_user_action(native(first));
    require(gtk_text_buffer_get_has_selection(native(first)), "An empty offline user action cleared the selection");
    if (!proxied) {
        require(editor_request_room_close(first) && editor_room_state(first) == RoomState::CloseUnconfirmed &&
                gtk_text_view_get_editable(editor_text_view(first)), "An offline close lost its editable draft");
    }
    const auto end = hick_editor_utf16_length(editor_snapshot(second)) - 2;
    require(editor_reveal(second, end), "Could not reveal the online insertion");
    g_signal_emit_by_name(editor_text_view(second), "insert-at-cursor", "!");
    check_text(first, "Offline " + source);
    check_text(second, "one 😀\r\nsecond line!\r\n");
    require(gtk_text_buffer_get_has_selection(native(first)), "The online edit immediately cleared the offline selection");
    settle_viewport();
    require(gtk_text_buffer_get_has_selection(native(first)), "The offline selection vanished while processing the online edit");
    if (proxied)
        room_marker(markers, "offline-edits");
    else
        editor_resume_room(first);
    await_room(first, second);
    require(gtk_text_buffer_get_has_selection(native(first)), "Reconnect cleared the local emoji selection");
    const std::string merged = "Offline one 😀\r\nsecond line!\r\n";
    await_text(first, merged);
    require(reading_offset() == 12, "A remote suffix edit discarded an unchanged native reading mark");
    await_text(second, merged);
    await_peer_selection(second, 10001, SourceSelection{14, 12});
    gtk_widget_activate_action(GTK_WIDGET(editor_text_view(first)), "text.undo", nullptr);
    await_text(first, "one 😀\r\nsecond line!\r\n");
    require(reading_offset() == 4, "Local Undo did not translate the native reading mark");
    await_text(second, "one 😀\r\nsecond line!\r\n");
    await_peer_selection(second, 10001, SourceSelection{6, 4});
    gtk_widget_activate_action(GTK_WIDGET(editor_text_view(first)), "text.redo", nullptr);
    await_text(first, merged);
    require(reading_offset() == 12, "Local Redo did not translate the native reading mark");
    await_text(second, merged);
    await_peer_selection(second, 10001, SourceSelection{14, 12});

    const auto history_before_delete = editor_update_since(second, {}).value();
    const auto final_end = hick_editor_utf16_length(editor_snapshot(first)) - 2;
    require(editor_reveal(first, final_end), "Could not reveal the final deletion");
    auto *buffer = native(first);
    GtkTextIter bang, after;
    gtk_text_buffer_get_iter_at_mark(buffer, &after, gtk_text_buffer_get_insert(buffer));
    bang = after;
    require(gtk_text_iter_backward_char(&bang) && gtk_text_iter_get_char(&bang) == '!',
            "The final edit was not a delete-only edit");
    gtk_text_buffer_delete(buffer, &bang, &after);
    const std::string final_source = "Offline one 😀\r\nsecond line\r\n";
    check_text(first, final_source);
    require(!editor_history_confirmed(first, history_before_delete),
            "A full response without the final delete set confirmed the room");
    bool closed = false, unconfirmed = false;
    require(editor_on_room_state(first, [&](RoomState state) {
        if (state == RoomState::Closed) {
            closed = true;
            gtk_window_destroy(a_window);
        }
        unconfirmed |= state == RoomState::CloseUnconfirmed;
    }), "Could not watch the room close");
    g_signal_connect(a_window, "close-request", G_CALLBACK(+[](GtkWindow *, gpointer data) -> gboolean {
        editor_request_room_close(GTK_WIDGET(data));
        return TRUE;
    }), first);
    gtk_window_close(a_window);
    require(!closed && editor_room_state(first) == RoomState::Closing &&
            !gtk_text_view_get_editable(editor_text_view(first)), "GTK did not await server confirmation before closing");
    GtkTextIter start;
    gtk_text_buffer_get_start_iter(buffer, &start);
    gtk_text_buffer_insert(buffer, &start, "too late", -1);
    check_text(first, final_source);
    const auto close_limit = g_get_monotonic_time() + 9 * G_TIME_SPAN_SECOND;
    while (!closed && !unconfirmed && g_get_monotonic_time() < close_limit) {
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(2000);
    }
    require(closed && !unconfirmed, "The server did not confirm the final delete-only edit");
    await_text(second, final_source);
    await_peer_selection(second, 10001, std::nullopt);
    gtk_window_destroy(b_window);
    std::cout << "GTK replicas merged offline edits, synchronized presence and confirmed the final deletion\n";
}
#endif

GtkWidget *find_widget(GtkWidget *parent, std::string_view name) {
    if (gtk_widget_get_name(parent) == name)
        return parent;
    for (auto *child = gtk_widget_get_first_child(parent); child; child = gtk_widget_get_next_sibling(child)) {
        if (auto *match = find_widget(child, name))
            return match;
    }
    return nullptr;
}

GtkWidget *find_button(GtkWidget *panel, std::string_view label) {
    for (auto *child = gtk_widget_get_first_child(gtk_frame_get_child(GTK_FRAME(panel)));
         child; child = gtk_widget_get_next_sibling(child)) {
        if (GTK_IS_BUTTON(child) && gtk_button_get_label(GTK_BUTTON(child)) == label)
            return child;
    }
    throw std::runtime_error("GTK Find button is missing");
}

template <typename Condition>
void await_find(Condition ready, const char *failure) {
    const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    while (!ready() && g_get_monotonic_time() < deadline) {
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(1000);
    }
    require(ready(), failure);
}

void check_find(GtkWindow *window, const char *fixture) {
    std::ifstream input(fixture, std::ios::binary);
    require(bool(input), "Could not open the .NET search fixture");
    const std::string blazor(std::istreambuf_iterator<char>{input}, {});
    const std::string prefix(65'534, 'x');
    const std::string marker = "🐝𐐀Marker", folded = "🐝𐐨marker", replacement = "\uFEFFé replaced";
    std::string middle = "\r\n";
    for (int index = 0; index < 128; ++index)
        middle += blazor;
    const auto source = prefix + marker + middle + folded + "\r\naaa\r\n";
    const auto changed = prefix + replacement + middle + replacement + "\r\naaa\r\n";
    auto *editor = mount_widget(window, create_editor(source));
    auto *view = GTK_WIDGET(editor_text_view(editor));
    const auto width = gtk_widget_get_width(view), height = gtk_widget_get_height(view);
    require(gtk_widget_activate_action(view, "search.find", nullptr), "GTK Find action is missing");
    auto *panel = find_widget(editor, "source-find-panel");
    require(panel && gtk_widget_get_visible(panel), "GTK Find did not open its overlay");
    while (g_main_context_iteration(nullptr, FALSE)) {}
    require(gtk_widget_get_width(view) == width && gtk_widget_get_height(view) == height,
        "Opening Find moved or resized the GTK editor");
    auto *query = GTK_EDITABLE(find_widget(panel, "source-find-query"));
    auto *text = GTK_EDITABLE(find_widget(panel, "source-find-replacement"));
    auto *exact = GTK_CHECK_BUTTON(find_widget(panel, "source-find-case"));
    auto *status = GTK_LABEL(find_widget(panel, "source-find-status"));
    auto *replace = find_button(panel, "Replace");
    auto *replace_all = find_button(panel, "Replace all");
    auto *previous = find_button(panel, "Previous");
    const auto status_is = [status](std::string_view label) { return gtk_label_get_text(status) == label; };
    const auto selected = [&]() {
        GtkTextIter start, end;
        if (!gtk_text_buffer_get_selection_bounds(native(editor), &start, &end))
            return std::string();
        const std::unique_ptr<gchar, decltype(&g_free)> value(
            gtk_text_buffer_get_text(native(editor), &start, &end, TRUE), g_free);
        return std::string(value.get());
    };
    gtk_editable_set_text(query, marker.c_str());
    gtk_check_button_set_active(exact, TRUE);
    g_signal_emit_by_name(query, "activate");
    await_find([&] { return selected() == marker; }, "Exact GTK Find missed the scan boundary");
    require(gtk_text_buffer_get_char_count(native(editor)) <= 32'768, "Find expanded the native window");
    gtk_check_button_set_active(exact, FALSE);
    g_signal_emit_by_name(query, "activate");
    await_find([&] { return selected() == folded; }, "Case-insensitive GTK Find missed the distant supplementary match");
    g_signal_emit_by_name(previous, "clicked");
    await_find([&] { return selected() == marker; }, "Previous did not return to the first match");
    g_signal_emit_by_name(previous, "clicked");
    await_find([&] { return selected() == folded; }, "Previous did not wrap");

    gtk_editable_set_text(text, replacement.c_str());
    gtk_text_view_set_editable(editor_text_view(editor), FALSE);
    require(!gtk_widget_get_sensitive(replace) && !gtk_widget_get_sensitive(replace_all),
        "GTK enabled replacement on read-only source");
    gtk_text_view_set_editable(editor_text_view(editor), TRUE);
    g_signal_emit_by_name(replace, "clicked");
    require(status_is("Replaced match."), "GTK could not replace one match");
    require(gtk_widget_activate_action(view, "text.undo", nullptr), "GTK could not undo a single replacement");
    check_text(editor, source);
    require(selected() == folded, "Undo did not restore the original matched selection");

    g_signal_emit_by_name(replace_all, "clicked");
    await_find([&] { return status_is("Replaced 2 matches."); }, "GTK did not replace both matches");
    check_text(editor, changed);
    require(gtk_widget_activate_action(view, "text.undo", nullptr), "GTK could not undo Replace All");
    check_text(editor, source);
    require(selected() == folded, "Undo of Replace All did not restore selection");
    require(gtk_widget_activate_action(view, "text.redo", nullptr), "GTK could not redo Replace All");
    check_text(editor, changed);

    gtk_editable_set_text(query, replacement.c_str());
    g_signal_emit_by_name(replace_all, "clicked");
    require(gtk_widget_activate_action(view, "text.undo", nullptr), "Could not change source during a GTK search");
    await_find([&] { return status_is("Source or selection changed. Find again."); }, "GTK accepted a stale batch");
    check_text(editor, source);

    gtk_editable_set_text(query, "aa");
    gtk_editable_set_text(text, "!");
    require(editor_reveal(editor, hick_editor_utf16_length(editor_snapshot(editor))), "Could not reach the overlapping tail");
    g_signal_emit_by_name(previous, "clicked");
    await_find([&] { return selected() == "aa"; }, "Previous missed the overlapping tail");
    g_signal_emit_by_name(replace, "clicked");
    check_text(editor, source.substr(0, source.size() - 4) + "!\r\n");
    g_signal_emit_by_name(find_button(panel, "×"), "clicked");
    await_find([&] { return !gtk_widget_get_visible(panel) && gtk_root_get_focus(GTK_ROOT(window)) == view; },
        "Closing Find did not return focus to the native editor");

    const std::string dense(10'001, 'a');
    auto *dense_editor = mount_widget(window, create_editor(dense));
    editor_open_find(dense_editor);
    panel = find_widget(dense_editor, "source-find-panel");
    gtk_editable_set_text(GTK_EDITABLE(find_widget(panel, "source-find-query")), "a");
    status = GTK_LABEL(find_widget(panel, "source-find-status"));
    g_signal_emit_by_name(find_button(panel, "Replace all"), "clicked");
    await_find([&] { return std::string_view(gtk_label_get_text(status)).starts_with("Too many"); },
        "GTK did not refuse a batch above the match limit");
    check_text(dense_editor, dense);
    std::cout << "GTK searched " << source.size()
        << " bytes, restored exact source and selection with one Undo, and rejected stale and excessive batches\n";
}

#ifdef HICK_EDITOR_GTK_COLLABORATION
void check_replica_find(GtkWindow *window) {
    auto *other = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(other, 680, 400);
    auto *local = mount_widget(window, create_collaborative_editor(81));
    auto *peer = mount_widget(other, create_collaborative_editor(82));
    const std::string seed_text = "mark mid mark";
    const std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)> seed(
        hick_editor_replica_open(83), hick_editor_replica_close);
    const std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)> empty(
        hick_editor_replica_snapshot(seed.get()), hick_editor_release);
    const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> seeded(
        hick_editor_replica_replace(seed.get(), empty.get(), 0, 0,
            reinterpret_cast<const uint8_t *>(seed_text.data()), seed_text.size()), hick_editor_blob_close);
    require(bool(seeded), "Could not create the seed for GTK Replace All");
    const std::span<const uint8_t> seed_packet(hick_editor_blob_data(seeded.get()), hick_editor_blob_len(seeded.get()));
    require(editor_apply_update(local, seed_packet) == ReplicaUpdate::Applied &&
        editor_apply_update(peer, seed_packet) == ReplicaUpdate::Applied, "Could not seed both GTK replicas");
    std::vector<std::vector<uint8_t>> local_packets, peer_packets;
    require(editor_on_local_update(local, [&](auto packet) { local_packets.push_back(std::move(packet)); }) &&
        editor_on_local_update(peer, [&](auto packet) { peer_packets.push_back(std::move(packet)); }),
        "Could not watch GTK search transactions");
    editor_open_find(local);
    auto *panel = find_widget(local, "source-find-panel");
    gtk_editable_set_text(GTK_EDITABLE(find_widget(panel, "source-find-query")), "mark");
    gtk_editable_set_text(GTK_EDITABLE(find_widget(panel, "source-find-replacement")), "\uFEFFé");
    g_signal_emit_by_name(find_button(panel, "Replace all"), "clicked");
    await_find([&] { return local_packets.size() == 1; }, "GTK Replace All did not emit one packet");
    require(editor_apply_update(peer, local_packets[0]) == ReplicaUpdate::Applied, "Peer rejected GTK Replace All");
    check_text(peer, "\uFEFFé mid \uFEFFé");
    require(editor_reveal(peer, 4), "Could not place the peer edit between matches");
    g_signal_emit_by_name(editor_text_view(peer), "insert-at-cursor", "!");
    await_find([&] { return peer_packets.size() == 1; }, "GTK peer did not emit its edit");
    require(editor_apply_update(local, peer_packets[0]) == ReplicaUpdate::Applied, "GTK search pane refused the peer edit");
    const auto replay = [&](const char *action, size_t packets, const char *expected) {
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(local)), action, nullptr),
            "GTK could not replay the batch in its native view");
        await_find([&] { return local_packets.size() == packets; }, "GTK history did not emit one packet");
        require(editor_apply_update(peer, local_packets.back()) == ReplicaUpdate::Applied,
            "Peer refused a GTK history packet");
        check_text(peer, expected);
        check_text(local, expected);
    };
    replay("text.undo", 2, "mark m!id mark");
    replay("text.redo", 3, "\uFEFFé m!id \uFEFFé");
    require(editor_on_local_update(local, {}) && editor_on_local_update(peer, {}),
        "Could not close the GTK test subscriptions");
    gtk_window_destroy(other);
    std::cout << "Two GTK replicas preserved a peer edit across one-step Replace All, Undo and Redo\n";
}
#endif

void check_code_wrap(GtkWindow *window) {
    std::string prefix = "/*\r\n";
    for (int row = 0; row < 36'000; ++row)
        prefix += "quoted, text.\r\n";
    std::string marker;
    for (int piece = 0; piece < 18; ++piece)
        marker += "alpha, beta ";
    marker += "🐝tail";
    const auto source = prefix + marker + "\r\n*/\r\n" + marker;
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = gtk_text_view_get_buffer(view);
    const auto wrapped = [&](bool protected_row) {
        GtkTextIter start, inside_first, inside_end, outside_first, outside_end;
        gtk_text_buffer_get_start_iter(buffer, &start);
        if (!gtk_text_iter_forward_search(&start, marker.c_str(), GTK_TEXT_SEARCH_TEXT_ONLY,
                                          &inside_first, &inside_end, nullptr) ||
            !gtk_text_iter_forward_search(&inside_end, marker.c_str(), GTK_TEXT_SEARCH_TEXT_ONLY,
                                          &outside_first, &outside_end, nullptr))
            return false;
        const auto split = [&](GtkTextIter a, GtkTextIter b) {
            gtk_text_iter_backward_char(&b);
            GdkRectangle first, last;
            gtk_text_view_get_iter_location(view, &a, &first);
            gtk_text_view_get_iter_location(view, &b, &last);
            return first.y != last.y;
        };
        auto *tags = gtk_text_iter_get_tags(&inside_first);
        const bool indexed = tags != nullptr;
        g_slist_free(tags);
        return indexed && split(outside_first, outside_end) && (split(inside_first, inside_end) != protected_row);
    };
    const auto await_layout = [&](bool protected_row) {
        const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        while (g_get_monotonic_time() < deadline) {
            if (wrapped(protected_row))
                return;
            if (!g_main_context_iteration(nullptr, FALSE))
                g_usleep(1000);
        }
        require(false, "GTK did not protect the multiline lexical run");
    };
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    require(editor_reveal(editor, prefix.size() + 5), "Could not reveal the tail of the multiline comment");
    settle_viewport();
    editor_set_code_wrap(editor, true);
    await_layout(true);
    check_text(editor, source);
    require(editor_reveal(editor, 0), "Could not reveal the comment opener");
    GtkTextIter first, end;
    gtk_text_buffer_get_iter_at_offset(buffer, &first, 0);
    gtk_text_buffer_get_iter_at_offset(buffer, &end, 2);
    gtk_text_buffer_select_range(buffer, &end, &first);
    gtk_text_buffer_begin_user_action(buffer);
    require(gtk_text_buffer_delete_selection(buffer, TRUE, TRUE), "Could not delete the original opener");
    g_signal_emit_by_name(view, "insert-at-cursor", "ok");
    gtk_text_buffer_end_user_action(buffer);
    require(editor_reveal(editor, prefix.size() + 5), "Could not return to the edited code");
    await_layout(false);
    check_text(editor, "ok" + source.substr(2));
    std::cout << "GTK kept multiline code runs intact with native wrapping and exact CRLF across a distant edit\n";
}

struct PointerText {
    std::string source, display;
    std::vector<size_t> bytes{0}, native_source{0}, native_bytes{0}, folded;
    explicit PointerText(std::string authored, std::vector<size_t> soft = {})
        : source(std::move(authored)), folded(std::move(soft)) {
        require(source.find('\0') == std::string::npos && g_utf8_validate(source.data(), source.size(), nullptr),
            "Pointer fixtures require valid UTF-8 without NUL");
        display.reserve(source.size());
        size_t units = 0;
        bool join = false;
        for (const char *at = source.c_str(); *at;) {
            const auto scalar = g_utf8_get_char(at);
            const auto *next = g_utf8_next_char(at);
            if (scalar > 0xffff) bytes.push_back(SIZE_MAX);
            units += scalar > 0xffff ? 2 : 1;
            bytes.push_back(size_t(next - source.c_str()));
            if (scalar == '\r') {
                require(*next == '\n', "Pointer fixtures require paired authored CRLF");
                join = std::binary_search(folded.begin(), folded.end(), units - 1);
            } else {
                if (scalar == '\n' && join) display += ' ';
                else display.append(at, next - at);
                join = false;
                native_source.push_back(units);
                native_bytes.push_back(display.size());
            }
            at = next;
        }
    }
    std::string selected_bytes(SourceSelection selected, bool stock = false) const {
        const auto [a, c] = std::minmax(selected.anchor, selected.caret);
        require(c < bytes.size() && bytes[a] != SIZE_MAX && bytes[c] != SIZE_MAX
            && std::binary_search(native_source.begin(), native_source.end(), a)
            && std::binary_search(native_source.begin(), native_source.end(), c),
            "Pointer source range split a scalar or CRLF");
        if (stock) {
            const auto first = std::lower_bound(native_source.begin(), native_source.end(), a) - native_source.begin();
            const auto last = std::lower_bound(native_source.begin(), native_source.end(), c) - native_source.begin();
            return display.substr(native_bytes[first], native_bytes[last] - native_bytes[first]);
        }
        return source.substr(bytes[a], bytes[c] - bytes[a]);
    }
};

#ifdef GDK_WINDOWING_X11
void dispatch_pointer(std::vector<std::string> arguments, std::function<void()> observe = {}, int seconds = 5) {
    arguments.insert(arguments.begin(), "xdotool");
    std::vector<char *> argv;
    for (auto &argument : arguments) argv.push_back(argument.data());
    argv.push_back(nullptr);
    const std::unique_ptr<GSubprocess, decltype(&g_object_unref)> process(
        g_subprocess_newv(const_cast<const gchar * const *>(argv.data()), G_SUBPROCESS_FLAGS_NONE, nullptr), g_object_unref);
    require(bool(process), "Could not launch X11 pointer dispatch");
    struct Completion { bool done = false, waited = false; } completion;
    g_subprocess_wait_async(process.get(), nullptr, +[](GObject *object, GAsyncResult *result, gpointer data) {
        auto &completion = *static_cast<Completion *>(data);
        completion.waited = g_subprocess_wait_finish(G_SUBPROCESS(object), result, nullptr);
        completion.done = true;
    }, &completion);
    const auto deadline = g_get_monotonic_time() + seconds * G_TIME_SPAN_SECOND;
    bool timed_out = false;
    std::exception_ptr observer_error;
    while (!completion.done) {
        if (!timed_out && g_get_monotonic_time() >= deadline) {
            timed_out = true; g_subprocess_force_exit(process.get());
        }
        while (g_main_context_iteration(nullptr, FALSE)) {}
        if (observe && !observer_error) {
            try { observe(); }
            catch (...) { observer_error = std::current_exception(); g_subprocess_force_exit(process.get()); }
        }
        if (!completion.done) g_usleep(1000);
    }
    if (observer_error) std::rethrow_exception(observer_error);
    require(!timed_out && completion.waited && g_subprocess_get_successful(process.get()), "X11 pointer dispatch failed");
    settle_viewport();
}
#endif

void check_pointer_parity(GtkWindow *window, const std::filesystem::path &directory, bool include_word) {
#ifdef GDK_WINDOWING_X11
    require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Run GTK pointer parity on an owned X11 display");
    std::string source = "one café 🐝 e\u0301 abc אבג ";
    for (int word = 0; word < 90; ++word) source += "wrap ";
    source += "\r\nsecond line\r\n";
    auto display = source;
    for (size_t at = 0; (at = display.find("\r\n", at)) != std::string::npos;) display.erase(at, 1);
    // Native GTK offsets count scalars and one displayed newline. Independently
    // walk the authored UTF-8 to verify the host's UTF-16/CRLF source mapping.
    const auto source_offset = [&](int scalar) {
        auto *at = source.c_str(); size_t units = 0;
        for (int index = 0; index < scalar; ++index) {
            require(*at, "Pointer selection exceeded authored text");
            if (at[0] == '\r' && at[1] == '\n') { at += 2; units += 2; }
            else { units += g_utf8_get_char(at) > 0xffff ? 2 : 1; at = g_utf8_next_char(at); }
        }
        return units;
    };
    struct State {
        std::string text, cursor;
        int anchor, caret, x, y, width, height;
        std::vector<uint8_t> pixels;
    };
    const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *profile) {
        auto *buffer = gtk_text_view_get_buffer(view);
        gint double_click_time = 0;
        g_object_get(gtk_settings_get_default(), "gtk-double-click-time", &double_click_time, nullptr);
        require(double_click_time > 0 && double_click_time <= 2000, "Native double click interval is outside the focused witness wait bound");
        auto *surface = gtk_native_get_surface(GTK_NATIVE(window));
        auto *pointer = gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_surface_get_display(surface)));
        require(pointer, "The GTK pointer replay has no native pointer device");
        const auto xid = std::to_string(gdk_x11_surface_get_xid(surface));
        struct Counts { int motion = 0, press = 0; std::string buttons; } counts;
        auto *controller = gtk_event_controller_legacy_new();
        gtk_event_controller_set_propagation_phase(controller, GTK_PHASE_CAPTURE);
        g_signal_connect(controller, "event", G_CALLBACK(+[](GtkEventControllerLegacy *, GdkEvent *event, gpointer data) -> gboolean {
            auto &counts = *static_cast<Counts *>(data);
            if (gdk_event_get_surface(event)) {
                if (gdk_event_get_event_type(event) == GDK_MOTION_NOTIFY) ++counts.motion;
                if (gdk_event_get_event_type(event) == GDK_BUTTON_PRESS) ++counts.press;
                if (gdk_event_get_event_type(event) == GDK_BUTTON_PRESS || gdk_event_get_event_type(event) == GDK_BUTTON_RELEASE)
                    counts.buttons += std::to_string(int(gdk_event_get_event_type(event))) + ":" + std::to_string(gdk_event_get_time(event)) + ",";
            }
            return FALSE;
        }), &counts);
        gtk_widget_add_controller(GTK_WIDGET(view), controller);
        const auto remove = [view](GtkEventController *controller) { gtk_widget_remove_controller(GTK_WIDGET(view), controller); };
        const std::unique_ptr<GtkEventController, decltype(remove)> observation(controller, remove);
        const auto send = [&](std::vector<std::string> arguments) { dispatch_pointer(std::move(arguments)); };
        const auto move = [&](int scalar) {
            GtkTextIter iter; GdkRectangle cursor;
            gtk_text_buffer_get_iter_at_offset(buffer, &iter, scalar);
            gtk_text_view_get_cursor_locations(view, &iter, &cursor, nullptr);
            int x, y;
            gtk_text_view_buffer_to_window_coords(view, GTK_TEXT_WINDOW_WIDGET, cursor.x, cursor.y + cursor.height / 2, &x, &y);
            const graphene_point_t zero{0, 0}; graphene_point_t origin;
            require(gtk_widget_compute_point(GTK_WIDGET(view), GTK_WIDGET(window), &zero, &origin), "Could not map the GTK pointer target");
            send({"mousemove", "--window", xid, std::to_string(int(origin.x) + x), std::to_string(int(origin.y) + y)});
        };
        const auto click = [&](int scalar) { move(scalar); send({"click", "1"}); finish_native_gesture(GTK_WIDGET(view)); };
        std::vector<State> states;
        const auto capture = [&](const char *label) {
            settle_viewport();
            GtkTextIter first, last, anchor, caret; GdkRectangle location, visible;
            gtk_text_buffer_get_bounds(buffer, &first, &last);
            gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
            gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
            const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
            auto *cursor = gdk_surface_get_device_cursor(surface, pointer);
            if (!cursor) cursor = gdk_surface_get_cursor(surface);
            const auto *name = cursor ? gdk_cursor_get_name(cursor) : nullptr;
            gtk_text_view_get_cursor_locations(view, &caret, &location, nullptr);
            gtk_text_view_get_visible_rect(view, &visible);
            const auto stem = std::string(profile) + "-" + label;
            State state{text.get(), name ? name : "<default>", gtk_text_iter_get_offset(&anchor), gtk_text_iter_get_offset(&caret),
                location.x - visible.x, location.y - visible.y, visible.width, visible.height,
                capture_text_view(window, view, directory / (stem + ".png"))};
            require(state.text == display, "Pointer input changed native text");
            require(state.cursor == "text", "Native text hover did not expose an I-beam cursor");
            if (editor) {
                check_text(editor, source);
                const auto selected = editor_source_selection(editor);
                require(selected && selected->anchor == source_offset(state.anchor) && selected->caret == source_offset(state.caret),
                    "Pointer selection did not map to exact authored UTF-16 positions");
            }
            const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
            g_key_file_set_string(receipt.get(), "pointer", "nativeText", state.text.c_str());
            g_key_file_set_string(receipt.get(), "pointer", "cursor", state.cursor.c_str());
            g_key_file_set_integer(receipt.get(), "pointer", "anchorScalars", state.anchor);
            g_key_file_set_integer(receipt.get(), "pointer", "caretScalars", state.caret);
            g_key_file_set_int64(receipt.get(), "pointer", "expectedSourceAnchorUtf16", source_offset(state.anchor));
            g_key_file_set_int64(receipt.get(), "pointer", "expectedSourceCaretUtf16", source_offset(state.caret));
            g_key_file_set_integer(receipt.get(), "pointer", "doubleClickTimeMs", double_click_time);
            g_key_file_set_integer(receipt.get(), "pointer", "nativeMotionEvents", counts.motion);
            g_key_file_set_integer(receipt.get(), "pointer", "nativeButtonPresses", counts.press);
            g_key_file_set_string(receipt.get(), "pointer", "buttonTimeline", counts.buttons.c_str());
            require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr), "Could not retain native pointer state");
            states.push_back(std::move(state));
        };
        send({"windowfocus", "--sync", xid});
        click(0); // Normalize the stock buffer's initial insertion mark through real input.
        move(5); capture("hover");
        click(5); capture("click");
        const auto drag = [&](int from, int to, const char *name) {
            click(0); move(from); send({"mousedown", "1"}); move(to); send({"mouseup", "1"});
            finish_native_gesture(GTK_WIDGET(view)); capture(name);
        };
        drag(4, 8, "forward");
        require(states.back().anchor == 4 && states.back().caret == 8, "Forward pointer drag missed cafe");
        drag(8, 4, "backward");
        require(states.back().anchor == 8 && states.back().caret == 4, "Backward pointer drag lost its direction");
        GtkTextIter head, continuation; GdkRectangle a, b;
        gtk_text_buffer_get_iter_at_offset(buffer, &head, 4); gtk_text_buffer_get_iter_at_offset(buffer, &continuation, 82);
        gtk_text_view_get_cursor_locations(view, &head, &a, nullptr); gtk_text_view_get_cursor_locations(view, &continuation, &b, nullptr);
        require(b.y > a.y, "The pointer fixture did not cross a visual wrap");
        drag(4, 82, "wrapped");
        move(0); send({"keydown", "Shift_L"}); send({"click", "1"}); send({"keyup", "Shift_L"});
        finish_native_gesture(GTK_WIDGET(view)); capture("shift");
        if (include_word) {
            const auto second = int(g_utf8_pointer_to_offset(display.c_str(), display.c_str() + display.find("second")));
            move(second + 2);
            // End the earlier gesture before testing an independent double click.
            const auto next_gesture = g_get_monotonic_time() + (double_click_time + 20) * G_TIME_SPAN_MILLISECOND;
            while (g_get_monotonic_time() < next_gesture) {
                while (g_main_context_iteration(nullptr, FALSE)) {}
                g_usleep(1000);
            }
            // The main loop stays live throughout the external two-click sequence.
            send({"mousedown", "1", "sleep", "0.05", "mouseup", "1", "sleep", "0.10",
                "mousedown", "1", "sleep", "0.05", "mouseup", "1", "sleep", "0.10"});
            finish_native_gesture(GTK_WIDGET(view)); capture("word");
            require(std::min(states.back().anchor, states.back().caret) == second && std::max(states.back().anchor, states.back().caret) == second + 6,
                "Double click did not select the second-line word");
        }
        require(counts.motion > 0 && counts.press >= 7, "Native pointer events did not reach the GTK view");
        return states;
    };
    auto *stock = mount_stock_view(window, display, GTK_WRAP_WORD_CHAR);
    const auto baseline = replay(stock, nullptr, "stock");
    auto *editor = mount(window, source); editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    const auto embedded = replay(editor_text_view(editor), editor, "rust");
    require(baseline.size() == embedded.size(), "GTK pointer state count differed");
    for (size_t at = 0; at < baseline.size(); ++at) {
        const auto &a = baseline[at], &b = embedded[at];
        require(a.text == b.text && a.anchor == b.anchor && a.caret == b.caret && a.cursor == b.cursor,
            "GTK stock/embedded pointer text, direction or hover cursor differed");
        require(a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height && a.pixels == b.pixels,
            "GTK stock/embedded pointer geometry or pixels differed");
    }
    std::cout << "Matched " << baseline.size() << " real GTK X11 pointer/hover states with exact CRLF source mapping and native pixels\n";
#else
    throw std::runtime_error("The real pointer witness requires GTK's X11 backend");
#endif
}

void check_pointer_windows(GtkWindow *window, const std::filesystem::path &directory, bool rounded = false) {
#ifdef GDK_WINDOWING_X11
    require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Run pointer-window replay on an owned X11 display");
    std::string source = "café 🐝 e\u0301 ";
    for (int i = 0; i < 5000; ++i) source += "0123456789 ";
    source += "\r\n";
    const PointerText fixture(source);
    const auto &display = fixture.display;
    const auto &bytes = fixture.bytes;
    const auto &native_source = fixture.native_source;
    const auto units = native_source.back();
    const auto selected_bytes = [&](SourceSelection selected) { return fixture.selected_bytes(selected); };
    std::vector<uint8_t> stock_reading_pixels;
    int stock_reading_width = 0, stock_reading_height = 0;
    const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *profile) {
        auto *buffer = gtk_text_view_get_buffer(view);
        if (rounded) {
            pango_context_set_round_glyph_positions(gtk_text_view_get_ltr_context(view), TRUE);
            pango_context_set_round_glyph_positions(gtk_text_view_get_rtl_context(view), TRUE);
        }
        // Invalidate native layout equally in both profiles without changing text or font.
        GtkTextIter first, last; gtk_text_buffer_get_bounds(buffer, &first, &last);
        auto *refresh = gtk_text_buffer_create_tag(buffer, nullptr, "rise", 0, nullptr);
        gtk_text_buffer_apply_tag(buffer, refresh, &first, &last);
        settle_viewport();
        const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
        const auto width = gtk_widget_get_width(GTK_WIDGET(view));
        // Leave physical display space on both sides for native edge dragging.
        dispatch_pointer({"windowmove", xid, "200", "120"});
        const auto selected = [&] {
            if (editor) {
                const auto range = editor_source_selection(editor);
                require(bool(range), "Source selection unavailable outside native dispatch");
                return *range;
            }
            GtkTextIter a, c;
            gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_selection_bound(buffer));
            gtk_text_buffer_get_iter_at_mark(buffer, &c, gtk_text_buffer_get_insert(buffer));
            return SourceSelection{native_source.at(gtk_text_iter_get_offset(&a)), native_source.at(gtk_text_iter_get_offset(&c))};
        };
        for (bool backward : {false, true}) {
            const auto stem = std::string(profile) + (backward ? "-backward" : "-forward");
            dispatch_pointer({"windowfocus", "--sync", xid, "mousemove", "--window", xid,
                std::to_string(backward ? width - 16 : 0), "8", "click", "1", "sleep", "0.5", "mousedown", "1", "sleep", "0.08"});
            const auto start = selected();
            require(start.anchor == start.caret && (backward ? start.anchor > 512 : start.anchor == 0),
                "Pointer-window gesture did not start at an independent source caret");
            const auto initial_head = editor ? editor_source_offset(editor, 0).value() : 0;
            GtkTextIter end; gtk_text_buffer_get_end_iter(buffer, &end);
            const auto initial_tail = editor ? editor_source_offset(editor, gtk_text_iter_get_offset(&end)).value() : units;
            size_t maximum = start.caret, minimum = start.caret, maximum_head = initial_head, minimum_head = initial_head;
            std::ofstream csv(directory / (stem + ".csv"));
            require(bool(csv), "Could not retain pointer-window samples");
            csv << "us,sourceAnchor,sourceCaret,sliceHead,sliceTail,nativeAnchor,nativeCaret\n";
            const auto began = g_get_monotonic_time();
            auto next_sample = began;
            const auto observe = [&] {
                const auto now = g_get_monotonic_time();
                if (now < next_sample) return;
                next_sample = now + 20 * G_TIME_SPAN_MILLISECOND;
                const auto range = selected();
                require(range.anchor == start.anchor, "Held pointer drag lost its source anchor across a rebase");
                maximum = std::max(maximum, range.caret); minimum = std::min(minimum, range.caret);
                GtkTextIter a, c, end;
                gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_selection_bound(buffer));
                gtk_text_buffer_get_iter_at_mark(buffer, &c, gtk_text_buffer_get_insert(buffer));
                gtk_text_buffer_get_end_iter(buffer, &end);
                const auto head = editor ? editor_source_offset(editor, 0).value() : 0;
                const auto tail = editor ? editor_source_offset(editor, gtk_text_iter_get_offset(&end)).value() : units;
                maximum_head = std::max(maximum_head, head); minimum_head = std::min(minimum_head, head);
                if (editor) {
                    require(editor_source_offset(editor, gtk_text_iter_get_offset(&a)).value() == std::clamp(range.anchor, head, tail)
                        && editor_source_offset(editor, gtk_text_iter_get_offset(&c)).value() == range.caret,
                        "Native pointer highlight does not clip the full directed source range");
                }
                csv << now - began << ',' << range.anchor << ',' << range.caret << ',' << head << ',' << tail << ','
                    << gtk_text_iter_get_offset(&a) << ',' << gtk_text_iter_get_offset(&c) << '\n';
            };
            std::vector<std::string> motion;
            for (int step = 0; step < (backward ? 120 : 80); ++step) {
                const auto batch = std::vector<std::string>{"mousemove", "--window", xid, "--",
                    std::to_string((backward ? -100 : width + 100) + step % 2), "8", "sleep", "0.05"};
                motion.insert(motion.end(), batch.begin(), batch.end());
            }
            motion.insert(motion.end(), {"mouseup", "1", "sleep", "0.2"});
            dispatch_pointer(std::move(motion), observe, 8);
            observe();
            const auto final = selected();
            require(final.anchor == start.anchor && (backward ? final.caret == 0 : maximum > 768),
                "Native pointer motion did not extend the directed source selection");
            if (editor) {
                require(backward ? minimum_head < initial_head : maximum_head > initial_head && maximum > initial_tail,
                    "Held pointer did not cross a mounted source boundary");
                check_text(editor, source);
            }
            capture_text_view(window, view, directory / (stem + ".png"));
            dispatch_pointer({"key", "ctrl+c"});
            require(clipboard_text(GTK_WIDGET(view)) == selected_bytes(final), "Pointer Copy used a clipped native range");
            if (editor && backward) {
                auto removed = source;
                const auto [a, c] = std::minmax(final.anchor, final.caret);
                removed.erase(bytes[a], bytes[c] - bytes[a]);
                dispatch_pointer({"key", "ctrl+x"});
                finish_native_gesture(GTK_WIDGET(view));
                check_text(editor, removed);
                require(clipboard_text(GTK_WIDGET(view)) == selected_bytes(final), "Pointer Cut copied a clipped native range");
                dispatch_pointer({"key", "ctrl+z"});
                finish_native_gesture(GTK_WIDGET(view));
                check_text(editor, source);
                const auto restored = editor_source_selection(editor);
                require(restored && restored->anchor == final.anchor && restored->caret == final.caret,
                    "Undo did not restore the full directed pointer selection");
                settle_viewport();
                capture_text_view(window, view, directory / (stem + "-undo.png"));
            }
        }
        // Compare a fixed source origin after input; elapsed drag speed is not this oracle.
        const auto before_pan = selected();
        if (editor) {
            gtk_adjustment_set_value(editor_source_columns(editor), 1000);
        } else {
            const auto scalar = std::lower_bound(native_source.begin(), native_source.end(), size_t(1000));
            GtkTextIter origin; GdkRectangle glyph;
            gtk_text_buffer_get_iter_at_offset(buffer, &origin, int(scalar - native_source.begin()));
            gtk_text_view_get_iter_location(view, &origin, &glyph);
            gtk_adjustment_set_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)), glyph.x);
        }
        finish_native_gesture(GTK_WIDGET(view));
        settle_viewport();
        require(selected().anchor == before_pan.anchor && selected().caret == before_pan.caret,
            "Reading-origin comparison changed directed source selection");
        if (editor) check_text(editor, source);
        const auto pixels = capture_text_view(window, view, directory / (std::string(profile) + "-reading.png"));
        GdkRectangle visible, glyph, cursor; GtkTextIter first_reading, caret;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &first_reading, visible.x, visible.y);
        gtk_text_view_get_iter_location(view, &first_reading, &glyph);
        gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
        gtk_text_view_get_cursor_locations(view, &caret, &cursor, nullptr);
        const auto reading = editor ? editor_source_offset(editor, gtk_text_iter_get_offset(&first_reading)).value()
            : native_source.at(gtk_text_iter_get_offset(&first_reading));
        require(reading == 1000, "Fixed reading origin did not reveal its requested source glyph");
        const bool ltr_round = pango_context_get_round_glyph_positions(gtk_text_view_get_ltr_context(view));
        const bool rtl_round = pango_context_get_round_glyph_positions(gtk_text_view_get_rtl_context(view));
        require(!rounded || (ltr_round && rtl_round), "Native context discarded rounded glyph positions");
        const auto height = gtk_widget_get_height(GTK_WIDGET(view));
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> state(g_key_file_new(), g_key_file_unref);
        g_key_file_set_integer(state.get(), "reading", "sourceUtf16", reading);
        g_key_file_set_double(state.get(), "reading", "nativeHorizontal", gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view))));
        g_key_file_set_integer(state.get(), "reading", "glyphInsetX", glyph.x - visible.x);
        g_key_file_set_integer(state.get(), "reading", "caretX", cursor.x - visible.x);
        g_key_file_set_integer(state.get(), "reading", "width", width);
        g_key_file_set_integer(state.get(), "reading", "height", height);
        g_key_file_set_boolean(state.get(), "reading", "ltrRoundGlyphs", ltr_round);
        g_key_file_set_boolean(state.get(), "reading", "rtlRoundGlyphs", rtl_round);
        require(g_key_file_save_to_file(state.get(), (directory / (std::string(profile) + "-reading.ini")).c_str(), nullptr),
            "Could not retain native reading geometry");
        if (!editor) {
            stock_reading_pixels = pixels; stock_reading_width = width; stock_reading_height = height;
        } else if (rounded) {
            require(width == stock_reading_width, "Rounded native reading viewport widths differ");
            const auto shared_bytes = size_t(width) * 4 * std::min(height, stock_reading_height);
            require(std::equal(pixels.begin(), pixels.begin() + shared_bytes, stock_reading_pixels.begin()),
                "Rounded native reading glyph pixels differ in the common viewport region");
        }
    };
    auto *stock = mount_stock_view(window, display, GTK_WRAP_NONE);
    replay(stock, nullptr, "stock");
    auto *editor = mount(window, source);
    replay(editor_text_view(editor), editor, "rust");
    std::cout << "Preserved real GTK forward/backward pointer anchors across source windows, Copy and Cut/Undo\n";
#else
    throw std::runtime_error("The pointer-window witness requires GTK's X11 backend");
#endif
}
class PointerProseArrival {
public:
    PointerProseArrival(GtkWindow *window, GtkTextView *view, GtkWidget *editor, const PointerText &fixture,
                        std::filesystem::path prefix, bool enabled, bool continuous)
        : window_(window), view_(view), editor_(editor), fixture_(fixture), prefix_(std::move(prefix)), enabled_(enabled && editor), continuous_(continuous) {
        if (!enabled_) return;
        buffer_ = gtk_text_view_get_buffer(view_);
        source_ = editor_capture_source(editor_);
        require(bool(source_), "Could not capture the source before deferred prose input");
        clock_ = gtk_widget_get_frame_clock(GTK_WIDGET(view_));
        require(clock_, "Deferred prose has no native frame clock");
        g_object_ref(view_); g_object_ref(buffer_); g_object_ref(clock_);
        paint_handler_ = g_signal_connect_after(clock_, "after-paint", G_CALLBACK(+[](GdkFrameClock *, gpointer data) {
            ++static_cast<PointerProseArrival *>(data)->paints_;
        }), this);
        motion_ = gtk_event_controller_legacy_new();
        gtk_event_controller_set_propagation_phase(motion_, GTK_PHASE_CAPTURE);
        g_signal_connect(motion_, "event", G_CALLBACK(+[](GtkEventControllerLegacy *, GdkEvent *event, gpointer data) -> gboolean {
            if (gdk_event_get_event_type(event) == GDK_MOTION_NOTIFY) {
                auto &arrival = *static_cast<PointerProseArrival *>(data);
                arrival.last_motion_ = g_get_monotonic_time(); ++arrival.motions_;
            }
            return FALSE;
        }), this);
        gtk_widget_add_controller(GTK_WIDGET(view_), motion_);
    }
    ~PointerProseArrival() {
        if (motion_) gtk_widget_remove_controller(GTK_WIDGET(view_), motion_);
        if (enabled_) {
            g_signal_handler_disconnect(clock_, paint_handler_);
            g_object_unref(clock_); g_object_unref(buffer_); g_object_unref(view_);
        }
    }
    PointerProseArrival(const PointerProseArrival &) = delete;
    bool ready() const { return !enabled_ || rendered_; }
    bool projected() const { return !enabled_ || applied_; }
    void capture_literal() const {
        if (!enabled_) return;
        GtkTextIter iter;
        gtk_text_buffer_get_iter_at_offset(buffer_, &iter, int(fixture_.folded.front()));
        require(gtk_text_iter_get_char(&iter) == '\n', "Deferred prose did not begin with readable literal source");
        check_text(editor_, fixture_.source);
        capture_text_view(window_, view_, prefix_.string() + "-literal.png");
    }
    void observe(gint64 now, gint64 began, size_t marks) {
        if (!enabled_) return;
        require(editor_text_view(editor_) == view_ && gtk_text_view_get_buffer(view_) == buffer_, "Deferred metadata replaced a native editor surface");
        if (applied_) { capture_after_paint(began); return; }
        if (now - began <= G_TIME_SPAN_SECOND) return;
        if (!started_) {
            require(marks > 0, "No native drag preceded the classification worker");
            started_ = now - began; launch_marks_ = marks;
            work_ = std::async(std::launch::async, [source = source_, starts = fixture_.folded] {
                return prepare_prose_endings(source, starts);
            });
        }
        if (!submitted_ && work_.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready) {
            if (!ready_observed_) ready_observed_ = now - began;
            if (continuous_ || now - last_motion_ > 120 * G_TIME_SPAN_MILLISECOND) {
                require(button_held(), "Deferred prose missed the held native quiet interval");
                before_ = editor_source_selection(editor_);
                submission_motions_ = motions_;
                auto endings = work_.get();
                require(before_ && bool(endings) && editor_set_prose_endings(editor_, std::move(endings)),
                    "Could not admit worker metadata during a held gesture");
                submitted_ = now - began; submission_marks_ = marks;
            }
        }
        if (!submitted_) return;
        const auto head = editor_source_offset(editor_, 0).value();
        GtkTextIter last;
        gtk_text_buffer_get_end_iter(buffer_, &last);
        const auto tail = editor_source_offset(editor_, gtk_text_iter_get_offset(&last)).value();
        const auto ending = std::lower_bound(fixture_.folded.begin(), fixture_.folded.end(), head);
        require(ending != fixture_.folded.end() && *ending + 2 <= tail, "No complete declared ending in the arrival window");
        const auto base = std::lower_bound(fixture_.native_source.begin(), fixture_.native_source.end(), head);
        const auto join = std::lower_bound(fixture_.native_source.begin(), fixture_.native_source.end(), *ending) - base;
        GtkTextIter iter;
        gtk_text_buffer_get_iter_at_offset(buffer_, &iter, int(join));
        const auto scalar = gtk_text_iter_get_char(&iter);
        require(scalar == '\n' || scalar == ' ', "Unexpected native soft-ending character");
        if (scalar == '\n') return; // Admission queues projection; it is not a completion receipt.
        const auto after = editor_source_selection(editor_);
        require(button_held(), "Projection arrived after button release");
        require(continuous_ ? motions_ > submission_motions_ : motions_ == submission_motions_,
            "Projection missed the requested motion or quiet interval");
        require(after && before_->anchor == after->anchor && (continuous_ || before_->caret == after->caret),
            "Applied paragraph metadata changed the directed source selection");
        require(editor_text_view(editor_) == view_ && gtk_text_view_get_buffer(view_) == buffer_
            && hick_editor_snapshot_matches(source_.get(), editor_snapshot(editor_)), "Metadata replaced the editor or source revision");
        require(editor_source_offset(editor_, int(join)).value() == *ending
            && editor_source_offset(editor_, int(join + 1)).value() == *ending + 2, "Arrived space lost its authored CRLF bounds");
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> result(g_key_file_new(), g_key_file_unref);
        require(prove_balancing(head, tail, result.get()), "Arrived prose never differed from native greedy layout");
        const auto number = [&](const char *key, gint64 value) { g_key_file_set_int64(result.get(), "arrival", key, value); };
        number("workerLaunchedUs", started_); number("workerReadyObservedUs", ready_observed_);
        number("admittedUs", submitted_); number("appliedUs", now - began);
        number("marksAtLaunch", launch_marks_); number("marksAtAdmission", submission_marks_); number("marksAtApplication", marks);
        number("motionsAtAdmission", submission_motions_); number("motionsAtApplication", motions_);
        number("sourceAnchorBefore", before_->anchor); number("sourceCaretBefore", before_->caret);
        number("sourceAnchorAfter", after->anchor); number("sourceCaretAfter", after->caret);
        number("sourceHead", head); number("sourceTail", tail); number("projectedEndingSource", *ending);
        for (const auto *key : {"button1Held", "editorIdentityPreserved", "bufferIdentityPreserved", "sourceRevisionPreserved"})
            g_key_file_set_boolean(result.get(), "arrival", key, TRUE);
        require(g_key_file_save_to_file(result.get(), (prefix_.string() + "-arrival.ini").c_str(), nullptr), "Could not retain metadata arrival proof");
        applied_ = true;
        applied_at_ = now - began;
        application_paints_ = paints_;
    }
private:
    void capture_after_paint(gint64 began) {
        if (rendered_ || paints_ <= application_paints_ || !button_held()) return;
        const auto pixels = capture_widget(window_, GTK_WIDGET(view_), prefix_.string() + "-arrival.png", true);
        if (pixels.empty()) return;
        const auto range = editor_source_selection(editor_);
        require(range && hick_editor_snapshot_matches(source_.get(), editor_snapshot(editor_)), "Arrival paint changed source revision");
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> result(g_key_file_new(), g_key_file_unref);
        g_key_file_set_int64(result.get(), "render", "projectionAppliedUs", applied_at_);
        g_key_file_set_int64(result.get(), "render", "captureCompletedUs", g_get_monotonic_time() - began);
        g_key_file_set_int64(result.get(), "render", "paintsAtApplication", application_paints_);
        g_key_file_set_int64(result.get(), "render", "paintsAtCapture", paints_);
        g_key_file_set_int64(result.get(), "render", "sourceAnchorAtCapture", range->anchor);
        g_key_file_set_int64(result.get(), "render", "sourceCaretAtCapture", range->caret);
        g_key_file_set_boolean(result.get(), "render", "button1Held", TRUE);
        require(g_key_file_save_to_file(result.get(), (prefix_.string() + "-render.ini").c_str(), nullptr), "Could not retain arrival paint proof");
        rendered_ = true;
    }
    bool button_held() const {
        auto *pointer = gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_display_get_default()));
        GdkModifierType mask = GdkModifierType(0); double x = 0, y = 0;
        gdk_surface_get_device_position(gtk_native_get_surface(GTK_NATIVE(window_)), pointer, &x, &y, &mask);
        return (mask & GDK_BUTTON1_MASK) != 0;
    }
    bool prove_balancing(size_t head, size_t tail, GKeyFile *result) const {
        const auto base = std::lower_bound(fixture_.native_source.begin(), fixture_.native_source.end(), head);
        require(base != fixture_.native_source.end() && *base == head, "Arrival window starts outside the authored scalar index");
        int checked = 0;
        for (size_t i = 0; i < fixture_.folded.size(); ++i) {
            const auto begin = fixture_.folded[i] - fixture_.folded.front();
            const auto next = i + 1 < fixture_.folded.size() ? fixture_.folded[i + 1] - fixture_.folded.front() : fixture_.native_source.back();
            if (begin < head || next > tail) continue;
            const auto first = int(std::lower_bound(fixture_.native_source.begin(), fixture_.native_source.end(), begin) - base);
            const auto last = int(std::lower_bound(fixture_.native_source.begin(), fixture_.native_source.end(), next - 4) - base);
            GtkTextIter start, end;
            gtk_text_buffer_get_iter_at_offset(buffer_, &start, first);
            gtk_text_buffer_get_iter_at_offset(buffer_, &end, last);
            require(gtk_text_iter_starts_line(&start) && gtk_text_iter_ends_line(&end), "Arrived paragraph has incorrect native hard boundaries");
            const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_buffer_get_text(buffer_, &start, &end, TRUE), g_free);
            const std::unique_ptr<PangoLayout, decltype(&g_object_unref)> greedy(gtk_widget_create_pango_layout(GTK_WIDGET(view_), text.get()), g_object_unref);
            GdkRectangle visible; gtk_text_view_get_visible_rect(view_, &visible);
            pango_layout_set_width(greedy.get(), (visible.width - gtk_text_view_get_left_margin(view_) - gtk_text_view_get_right_margin(view_)) * PANGO_SCALE);
            pango_layout_set_wrap(greedy.get(), PANGO_WRAP_WORD_CHAR);
            std::vector<int> greedy_starts, actual_starts{0};
            for (int row = 0; row < pango_layout_get_line_count(greedy.get()); ++row)
                greedy_starts.push_back(int(g_utf8_strlen(text.get(), pango_layout_line_get_start_index(pango_layout_get_line_readonly(greedy.get(), row)))));
            auto row = start;
            while (gtk_text_view_forward_display_line(view_, &row) && gtk_text_iter_get_line(&row) == gtk_text_iter_get_line(&start)
                && gtk_text_iter_compare(&row, &end) < 0) actual_starts.push_back(gtk_text_iter_get_offset(&row) - first);
            if (actual_starts != greedy_starts) {
                g_key_file_set_int64(result, "layout", "paragraphSourceStart", begin);
                g_key_file_set_integer_list(result, "layout", "nativeBalancedStarts", actual_starts.data(), actual_starts.size());
                g_key_file_set_integer_list(result, "layout", "nativeGreedyStarts", greedy_starts.data(), greedy_starts.size());
                return true;
            }
            if (++checked == 4) break;
        }
        return false;
    }
    GtkWindow *window_; GtkTextView *view_; GtkWidget *editor_; GtkTextBuffer *buffer_ = nullptr;
    const PointerText &fixture_; std::filesystem::path prefix_; bool enabled_, continuous_, applied_ = false;
    SharedSource source_; GtkEventController *motion_ = nullptr;
    GdkFrameClock *clock_ = nullptr; gulong paint_handler_ = 0;
    size_t paints_ = 0, application_paints_ = 0; gint64 applied_at_ = 0; bool rendered_ = false;
    gint64 last_motion_ = 0, started_ = 0, ready_observed_ = 0, submitted_ = 0;
    size_t motions_ = 0, submission_motions_ = 0, launch_marks_ = 0, submission_marks_ = 0;
    std::optional<SourceSelection> before_;
    std::future<std::shared_ptr<const ProseEndings>> work_;
};

void check_whole_selection_ime(GtkWindow *window, const std::filesystem::path &directory) {
#ifdef GDK_WINDOWING_X11
    for (bool wide : {false, true}) for (const std::string action : {"commit", "cancel", "deny"}) {
        std::string source;
        for (int row = 0; row < 1200; ++row) source += "row café 🐝 e\u0301 0123456789" + std::string(wide ? " " : "\r\n");
        const PointerText fixture(source);
        auto *editor = mount(window, source); auto *view = editor_text_view(editor);
        editor_set_native_wrap(editor, wide ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE); settle_viewport();
        GtkIMContext *context = nullptr;
        const std::unique_ptr<GListModel, decltype(&g_object_unref)> controllers(gtk_widget_observe_controllers(GTK_WIDGET(view)), g_object_unref);
        for (guint n = 0; n < g_list_model_get_n_items(controllers.get()); ++n) {
            const std::unique_ptr<GObject, decltype(&g_object_unref)> item(G_OBJECT(g_list_model_get_item(controllers.get(), n)), g_object_unref);
            if (GTK_IS_EVENT_CONTROLLER_KEY(item.get())) context = gtk_event_controller_key_get_im_context(GTK_EVENT_CONTROLLER_KEY(item.get()));
            if (context) break;
        }
        require(context, "Whole-selection replay has no native IM context");
        const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
        dispatch_pointer({"windowfocus", "--sync", xid, "key", "ctrl+End", "key", "ctrl+a", "sleep", "0.15"});
        const auto stem = std::string(wide ? "wide-" : "rows-") + action;
        std::ofstream receipt(directory / (stem + ".csv")); receipt << "phase,sourceUnits,anchor,caret\n";
        const auto record = [&](const char *phase) {
            const auto selected = editor_source_selection(editor);
            require(bool(selected), "Whole-selection source range remained busy");
            receipt << phase << ',' << hick_editor_utf16_length(editor_snapshot(editor)) << ',' << selected->anchor << ',' << selected->caret << std::endl;
            return *selected;
        };
        record("before");
        g_signal_emit_by_name(context, "preedit-start"); check_text(editor, source);
        if (action == "cancel") g_signal_emit_by_name(context, "preedit-end");
        else {
            if (action == "deny") gtk_text_view_set_editable(view, FALSE);
            g_signal_emit_by_name(context, "commit", "候補🐝");
        }
        settle_viewport(); record("after");
        capture_text_view(window, view, directory / (stem + ".png"));
        if (action == "commit") {
            check_text(editor, "候補🐝");
            auto range = record("committed"); require(range.anchor == 4 && range.caret == 4, "IME whole replacement caret is not source UTF-16");
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Whole-selection IME Undo unavailable");
            settle_viewport(); check_text(editor, source);
            range = record("undo"); require(range.anchor == fixture.native_source.back() && range.caret == 0, "IME Undo lost the logical whole-source selection");
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr), "Whole-selection IME Redo unavailable");
            settle_viewport(); check_text(editor, "候補🐝"); record("redo");
        } else {
            check_text(editor, source);
            const auto range = record("restored");
            require(range.anchor == fixture.native_source.back() && range.caret == 0, "IME cancel or denied commit lost whole-source selection");
        }
    }
#else
    throw std::runtime_error("Whole-selection IME replay requires owned X11");
#endif
}

void check_buffer_ends(GtkWindow *window, const std::filesystem::path &directory) {
#ifdef GDK_WINDOWING_X11
    require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Buffer-end replay requires owned X11");
    for (bool wide : {false, true}) {
        std::string source;
        for (int row = 0; row < 1200; ++row) source += "row café 🐝 e\u0301 0123456789" + std::string(wide ? " " : "\r\n");
        const PointerText fixture(source);
        const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *profile) {
            settle_viewport();
            const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
            dispatch_pointer({"windowfocus", "--sync", xid});
            const auto stem = std::string(wide ? "wide-" : "rows-") + profile;
            std::ofstream receipt(directory / (stem + ".csv"));
            receipt << "key,anchor,caret,readOnly\n";
            const auto selected = [&]() {
                if (editor) return editor_source_selection(editor).value();
                auto *buffer = gtk_text_view_get_buffer(view); GtkTextIter a, c;
                gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_selection_bound(buffer));
                gtk_text_buffer_get_iter_at_mark(buffer, &c, gtk_text_buffer_get_insert(buffer));
                return SourceSelection{fixture.native_source.at(gtk_text_iter_get_offset(&a)), fixture.native_source.at(gtk_text_iter_get_offset(&c))};
            };
            const auto key = [&](const char *name, size_t anchor, size_t caret) {
                dispatch_pointer({"key", name, "sleep", "0.15"}); settle_viewport();
                const auto range = selected();
                receipt << name << ',' << range.anchor << ',' << range.caret << ',' << !gtk_text_view_get_editable(view) << std::endl;
                require(range.anchor == anchor && range.caret == caret, "Buffer-end navigation stopped at a mounted boundary or lost its source anchor");
                if (editor) check_text(editor, source);
            };
            const auto end = fixture.native_source.back();
            for (bool read_only : {false, true}) {
                gtk_text_view_set_editable(view, !read_only);
                key("ctrl+End", end, end);
                capture_text_view(window, view, directory / (stem + (read_only ? "-readonly-end.png" : "-end.png")));
                key("ctrl+shift+Home", end, 0);
                key("ctrl+shift+End", end, end);
                key("ctrl+Home", 0, 0);
                for (int n = 0; n < 4; ++n) dispatch_pointer({"key", "Right"});
                key("ctrl+shift+End", 4, end);
                dispatch_pointer({"key", "ctrl+c"});
                require(clipboard_text(GTK_WIDGET(view)) == fixture.selected_bytes({4, end}, !editor), "Buffer-end selection Copy lost authored source bytes");
                key("ctrl+shift+Home", 4, 0);
                key("ctrl+a", end, 0);
                key("ctrl+shift+Home", end, 0);
                key("ctrl+shift+End", end, end);
                key("ctrl+shift+Home", end, 0);
                capture_text_view(window, view, directory / (stem + (read_only ? "-readonly-home.png" : "-home.png")));
                key("ctrl+Home", 0, 0);
            }
        };
        replay(mount_stock_view(window, fixture.display, wide ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE), nullptr, "stock");
        auto *editor = mount(window, source);
        editor_set_native_wrap(editor, wide ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE);
        replay(editor_text_view(editor), editor, "rust");
    }
#else
    throw std::runtime_error("Buffer-end replay requires GTK X11");
#endif
}

void capture_wrapped_eof_geometry(GtkWindow *window, GtkTextView *view, GtkWidget *editor,
                                  const PointerText &fixture, const std::filesystem::path &prefix, std::optional<size_t> source_probe = {}, std::optional<size_t> overflow_transition = {}, bool transition_before_head = false, bool physical_raster = false) {
    settle_viewport();
    auto *buffer = gtk_text_view_get_buffer(view); GtkTextIter first, last;
    gtk_text_buffer_get_bounds(buffer, &first, &last);
    const auto source = [&](const GtkTextIter &iter) {
        const auto n = gtk_text_iter_get_offset(&iter);
        return editor ? editor_source_offset(editor, n).value() : fixture.native_source.at(n);
    };
    const auto head = source(first), tail = source(last);
    require(tail == fixture.native_source.back(), "EOF geometry did not mount the source tail");
    if (overflow_transition) require(*overflow_transition < tail
        && (editor && transition_before_head ? *overflow_transition < head : head < *overflow_transition),
        "Overflow transition is not on the declared side of the mounted head");
    const auto base = std::lower_bound(fixture.native_source.begin(), fixture.native_source.end(), head);
    require(base != fixture.native_source.end() && *base == head, "EOF geometry starts outside a source scalar");
    std::vector<int> native;
    auto row = first;
    for (;;) {
        const auto offset = int(source(row));
        if (native.empty() || native.back() != offset) native.push_back(offset);
        if (!gtk_text_view_forward_display_line(view, &row)) {
            if (gtk_text_iter_starts_line(&row) && native.back() != int(source(row))) native.push_back(int(source(row)));
            break;
        }
    }
    if (native.size() > 12) native.erase(native.begin(), native.end() - 12);
    GdkRectangle visible; gtk_text_view_get_visible_rect(view, &visible);
    // GTK 4.22 reserves one horizontal pixel for the cursor before shaping text.
    const auto width = visible.width - 1 - gtk_text_view_get_left_margin(view) - gtk_text_view_get_right_margin(view);
    require(width > 0, "EOF geometry has no usable native text width");
    const auto shape = [&](size_t begin) {
        const auto text = fixture.display.substr(fixture.native_bytes.at(begin));
        const std::unique_ptr<PangoLayout, decltype(&g_object_unref)> layout(pango_layout_new(gtk_text_view_get_ltr_context(view)), g_object_unref);
        pango_layout_set_text(layout.get(), text.c_str(), text.size());
        pango_layout_set_width(layout.get(), width * PANGO_SCALE);
        pango_layout_set_wrap(layout.get(), PANGO_WRAP_WORD_CHAR);
        std::vector<int> starts;
        const auto count = pango_layout_get_line_count(layout.get());
        for (int n = std::max(0, count - 12); n < count; ++n) {
            const auto *line = pango_layout_get_line_readonly(layout.get(), n);
            const auto scalar = begin + g_utf8_pointer_to_offset(text.c_str(), text.c_str() + line->start_index);
            starts.push_back(int(fixture.native_source.at(scalar)));
        }
        return starts;
    };
    auto full = shape(0), slice = shape(size_t(base - fixture.native_source.begin()));
    require(native == slice && (editor || native == full), "EOF Pango reference did not reproduce the native control");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> result(g_key_file_new(), g_key_file_unref);
    const auto number = [&](const char *key, gint64 value) { g_key_file_set_int64(result.get(), "geometry", key, value); };
    auto *vertical = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
    g_key_file_set_double(result.get(), "geometry", "verticalValue", gtk_adjustment_get_value(vertical));
    g_key_file_set_double(result.get(), "geometry", "verticalUpper", gtk_adjustment_get_upper(vertical));
    g_key_file_set_double(result.get(), "geometry", "verticalPage", gtk_adjustment_get_page_size(vertical));
    if (overflow_transition) {
        number("overflowTransitionSource", *overflow_transition);
        g_key_file_set_boolean(result.get(), "geometry", "overflowTransitionBeforeHead", *overflow_transition < head);
    }
    number("sourceHead", head); number("sourceTail", tail); number("viewportX", visible.x); number("viewportY", visible.y);
    number("viewportWidth", visible.width); number("viewportHeight", visible.height); number("shapingWidth", width);
    GtkTextIter point;
    gtk_text_view_get_iter_at_location(view, &point, visible.x + 20, visible.y + gtk_widget_get_height(GTK_WIDGET(view)) - 48);
    number("pointerSource", source(point));
    gtk_text_buffer_get_iter_at_mark(buffer, &point, gtk_text_buffer_get_insert(buffer));
    GdkRectangle caret; gtk_text_view_get_iter_location(view, &point, &caret);
    number("caretSource", source(point)); number("caretX", caret.x); number("caretY", caret.y); number("caretHeight", caret.height);
    g_key_file_set_integer_list(result.get(), "geometry", "nativeSourceRows", native.data(), native.size());
    g_key_file_set_integer_list(result.get(), "geometry", "wholeSourceRows", full.data(), full.size());
    g_key_file_set_integer_list(result.get(), "geometry", "sliceSourceRows", slice.data(), slice.size());
    g_key_file_set_boolean(result.get(), "geometry", "nativeMatchesWhole", native == full);
    g_key_file_set_boolean(result.get(), "geometry", "nativeMatchesSlice", native == slice);
    std::vector<int> hit_grid;
    for (int y : {40, 104, 168}) for (int x : {64, 200, 400, 520}) {
        require(x < visible.width && y < visible.height, "EOF hit grid exceeds the native viewport");
        GtkTextIter hit; gtk_text_view_get_iter_at_location(view, &hit, visible.x + x, visible.y + y);
        hit_grid.push_back(int(source(hit)));
    }
    g_key_file_set_integer_list(result.get(), "geometry", "sourceHitGrid", hit_grid.data(), hit_grid.size());
    if (source_probe) {
        int x = 0, y = 0;
        if (!editor) {
            const auto at = std::lower_bound(fixture.native_source.begin(), fixture.native_source.end(), *source_probe);
            require(at != fixture.native_source.end() && *at == *source_probe, "Context probe is not a source boundary");
            GtkTextIter probe; gtk_text_buffer_get_iter_at_offset(buffer, &probe, int(at - fixture.native_source.begin()));
            GdkRectangle glyph; gtk_text_view_get_iter_location(view, &probe, &glyph);
            x = glyph.x - visible.x + std::max(0, glyph.width / 2); y = glyph.y - visible.y + glyph.height / 2;
        } else {
            const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> stock(g_key_file_new(), g_key_file_unref);
            require(g_key_file_load_from_file(stock.get(), (prefix.parent_path() / "eof-stock.ini").c_str(), G_KEY_FILE_NONE, nullptr), "Could not load stock context-probe coordinates");
            x = g_key_file_get_integer(stock.get(), "geometry", "contextHitX", nullptr);
            y = g_key_file_get_integer(stock.get(), "geometry", "contextHitY", nullptr);
        }
        require(x >= 0 && x < visible.width && y >= 0 && y < visible.height, "Context probe lies outside native viewport");
        GtkTextIter hit; gtk_text_view_get_iter_at_location(view, &hit, visible.x + x, visible.y + y);
        number("contextProbeTarget", *source_probe); number("contextHitX", x); number("contextHitY", y); number("contextHitSource", source(hit));
    }
    if (editor) {
        size_t count = 0;
        while (count < size_t(gtk_text_buffer_get_char_count(buffer)) && editor_source_offset(editor, int(count + 1)) == std::optional<size_t>(head)) ++count;
        number("inferredPrefixUnits", count);
        std::vector<int> widths;
        for (size_t n = 0; n < count; ++n) {
            GtkTextIter at; gtk_text_buffer_get_iter_at_offset(buffer, &at, int(n));
            GdkRectangle glyph; gtk_text_view_get_iter_location(view, &at, &glyph); widths.push_back(glyph.width);
        }
        if (!widths.empty()) g_key_file_set_integer_list(result.get(), "geometry", "inferredPrefixWidths", widths.data(), widths.size());
    }
    g_key_file_set_string(result.get(), "geometry", "rasterSpace", physical_raster ? "window-parent-viewport" : "widget-local");
    g_key_file_set_string(result.get(), "geometry", "hitTestSpace", "native-widget-local");
    if (physical_raster) {
        graphene_point_t origin{0, 0}, position{};
        require(gtk_widget_compute_point(gtk_widget_get_parent(GTK_WIDGET(view)), GTK_WIDGET(window), &origin, &position),
            "Could not map the physical viewport origin");
        g_key_file_set_double(result.get(), "geometry", "captureWindowX", position.x);
        g_key_file_set_double(result.get(), "geometry", "captureWindowY", position.y);
    }
    require(g_key_file_save_to_file(result.get(), (prefix.string() + ".ini").c_str(), nullptr), "Could not retain EOF geometry");
    if (physical_raster) capture_physical_text_view(window, view, prefix.string() + ".png", prefix.string() + ".node");
    else capture_text_view(window, view, prefix.string() + ".png", prefix.string() + ".node");
    if (editor) {
        check_text(editor, fixture.source);
        require(editor_source_offset(editor, 0).value() == head, "EOF geometry changed its source window");
    }
}


void require_wrapped_eof_context(const std::filesystem::path &directory, std::string_view context, bool raster_required = false) {
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> stock(g_key_file_new(), g_key_file_unref), rust(g_key_file_new(), g_key_file_unref);
    require(g_key_file_load_from_file(stock.get(), (directory / "eof-stock.ini").c_str(), G_KEY_FILE_NONE, nullptr)
        && g_key_file_load_from_file(rust.get(), (directory / "eof-rust.ini").c_str(), G_KEY_FILE_NONE, nullptr), "Could not load native EOF context receipts");
    const bool rows = g_key_file_get_boolean(rust.get(), "geometry", "nativeMatchesWhole", nullptr);
    const bool point = g_key_file_get_int64(stock.get(), "geometry", "pointerSource", nullptr)
        == g_key_file_get_int64(rust.get(), "geometry", "pointerSource", nullptr);
    gsize stock_count = 0, rust_count = 0;
    const std::unique_ptr<gint, decltype(&g_free)> a(g_key_file_get_integer_list(stock.get(), "geometry", "sourceHitGrid", &stock_count, nullptr), g_free),
        b(g_key_file_get_integer_list(rust.get(), "geometry", "sourceHitGrid", &rust_count, nullptr), g_free);
    require(a && b && stock_count == 12 && rust_count == 12, "Native EOF context has no complete hit grid");
    const bool grid = std::equal(a.get(), a.get() + stock_count, b.get());
    const bool context_probe = !g_key_file_has_key(stock.get(), "geometry", "contextHitSource", nullptr)
        || (g_key_file_has_key(rust.get(), "geometry", "contextHitSource", nullptr)
            && g_key_file_get_int64(stock.get(), "geometry", "contextHitSource", nullptr) == g_key_file_get_int64(rust.get(), "geometry", "contextHitSource", nullptr));
    const std::unique_ptr<GdkTexture, decltype(&g_object_unref)> stock_frame(
        gdk_texture_new_from_filename((directory / "eof-stock.png").c_str(), nullptr), g_object_unref), rust_frame(
        gdk_texture_new_from_filename((directory / "eof-rust.png").c_str(), nullptr), g_object_unref);
    require(stock_frame && rust_frame, "Could not load native context frames");
    const bool same_size = gdk_texture_get_width(stock_frame.get()) == gdk_texture_get_width(rust_frame.get())
        && gdk_texture_get_height(stock_frame.get()) == gdk_texture_get_height(rust_frame.get());
    gint64 raster_difference = -1;
    if (same_size) {
        const auto stride = size_t(gdk_texture_get_width(stock_frame.get())) * 4;
        std::vector<uint8_t> a_pixels(stride * gdk_texture_get_height(stock_frame.get())), b_pixels(a_pixels.size());
        gdk_texture_download(stock_frame.get(), a_pixels.data(), stride); gdk_texture_download(rust_frame.get(), b_pixels.data(), stride);
        raster_difference = 0;
        for (size_t pixel = 0; pixel < a_pixels.size(); pixel += 4)
            if (!std::equal(a_pixels.begin() + pixel, a_pixels.begin() + pixel + 4, b_pixels.begin() + pixel)) ++raster_difference;
    }
    const auto prefix_count = g_key_file_get_int64(rust.get(), "geometry", "inferredPrefixUnits", nullptr);
    gsize width_count = 0;
    const std::unique_ptr<gint, decltype(&g_free)> widths(g_key_file_get_integer_list(rust.get(), "geometry", "inferredPrefixWidths", &width_count, nullptr), g_free);
    const bool prefix_zero = !prefix_count || (widths && width_count == size_t(prefix_count)
        && std::all_of(widths.get(), widths.get() + width_count, [](int width) { return width == 0; }));
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> comparison(g_key_file_new(), g_key_file_unref);
    g_key_file_set_string(comparison.get(), "comparison", "context", std::string(context).c_str());
    g_key_file_set_boolean(comparison.get(), "comparison", "wholeRowsMatch", rows);
    g_key_file_set_boolean(comparison.get(), "comparison", "pointerMatches", point);
    g_key_file_set_boolean(comparison.get(), "comparison", "hitGridMatches", grid);
    g_key_file_set_boolean(comparison.get(), "comparison", "contextProbeMatches", context_probe);
    g_key_file_set_boolean(comparison.get(), "comparison", "prefixZeroAdvance", prefix_zero);
    g_key_file_set_boolean(comparison.get(), "comparison", "rasterRequired", raster_required);
    g_key_file_set_boolean(comparison.get(), "comparison", "rasterDimensionsMatch", same_size);
    g_key_file_set_boolean(comparison.get(), "comparison", "rasterMatches", same_size && raster_difference == 0);
    g_key_file_set_int64(comparison.get(), "comparison", "rasterDifferentPixels", raster_difference);
    require(g_key_file_save_to_file(comparison.get(), (directory / "comparison.ini").c_str(), nullptr), "Could not retain native EOF context comparison");
    require(rows && point && grid && context_probe && prefix_zero, "Native EOF paragraph context differs from stock; inspect comparison.ini and endpoint receipts");
    require(!raster_required || (same_size && raster_difference == 0), "Native EOF viewport raster differs from stock; inspect comparison.ini and native scenes");
}

void check_pointer_vertical(GtkWindow *window, const std::filesystem::path &directory, bool partial_only, bool fast = false, bool code = false, bool prose = false, bool late = false, bool continuous = false, bool word = false, bool geometry_only = false, std::string_view layout_context = {}, bool raster_required = false, bool physical_raster = false) {
#ifdef GDK_WINDOWING_X11
    require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Run vertical pointer replay on an owned X11 display");
    std::string rows;
    for (int row = 0; row < 800; ++row) {
        rows += "row " + std::to_string(row) + " café 🐝 e\u0301 ";
        if (code) rows += "prefix prefix \"alpha, beta gamma delta epsilon zeta eta theta\" ";
        for (int n = 0; n < 5; ++n) rows += "0123456789 ";
        rows += "\r\n";
    }
    std::string line = "café 🐝 e\u0301 ";
    for (int n = 0; n < 5000; ++n) line += "token" + std::to_string(n) + " 0123456789 ";
    line += "\r\n";
    if (layout_context == "rtl") line = "مرحبا " + line;
    else if (layout_context == "override") line = "\u202e" + line;
    else if (layout_context == "override-pop") line = "\u202ehidden\u202c" + line;
    else if (layout_context == "override-nested") line = "\u202eouter\u202dinner\u202c" + line;
    else if (layout_context == "override-rtl") line = "مرحبا \u202e" + line;
    else if (layout_context == "override-isolate") line = "\u202eouter\u2066" + line;
    else if (layout_context == "isolate-rtl") line = "مرحبا \u2066" + line;
    else if (layout_context == "isolate-nested") line = "\u202eouter\u2066inner\u2067" + line;
    else if (layout_context == "isolate-pop") line = "\u202eouter\u2066inner\u2069" + line;
    else if (layout_context == "fsi-ltr") line = "\u202eouter\u2068" + line;
    else if (layout_context == "fsi-rtl") line = "\u202eouter\u2068אב " + line;
    else if (layout_context == "fsi-skip") line = "\u202eouter\u2068\u2067אב\u2069" + line;
    else if (layout_context == "overflow" || layout_context == "overflow-pop" || layout_context == "overflow-isolate-pop"
        || layout_context == "overflow-unwind" || layout_context == "overflow-budget" || layout_context == "overflow-neutral-isolate-pop"
        || layout_context == "overflow-isolate-post") {
        const bool isolated = layout_context == "overflow-isolate-pop" || layout_context == "overflow-neutral-isolate-pop" || layout_context == "overflow-isolate-post";
        const bool neutral = layout_context == "overflow-neutral-isolate-pop";
        std::string controls = neutral ? "\u202e" : "";
        for (int n = 0; n < (layout_context == "overflow-budget" ? 2000 : 128); ++n) controls += neutral ? "\u202a" : "\u202e";
        if (isolated) controls += "\u2067\u2066\u2067\u2066";
        line = controls + line;
        if (layout_context != "overflow" && layout_context != "overflow-budget") {
            line.resize(line.size() - 2); line += "before-overflow-pop ";
            if (isolated) line += "\u2069\u2069\u2069";
            for (int n = 0; n < (layout_context == "overflow-unwind" ? 140 : 70); ++n) line += "\u202c";
            if (isolated) {
                line += "\u2069";
                for (int n = 0; n < 60; ++n) line += "\u202c";
            }
            for (int n = 0; n < (layout_context == "overflow-isolate-post" ? 4000 : 40); ++n) line += "tail alpha beta 0123456789 ";
            line += "after-overflow אב 12-34\r\n";
        }
    }
    else require(layout_context.empty() || layout_context == "ltr" || layout_context == "implicit-digits" || layout_context == "implicit-aligned"
        || layout_context == "implicit-isolate" || layout_context == "implicit-latin" || layout_context == "implicit-bracket" || layout_context == "implicit-bracket-nested" || layout_context == "implicit-bracket-unicode" || layout_context == "implicit-bracket-closed" || layout_context == "implicit-bracket-numbers" || layout_context == "implicit-bracket-preceding-number", "Unknown EOF paragraph context");
    if (layout_context == "implicit-digits") {
        line = "مرحبا "; for (int n = 0; n < 5000; ++n) line += "12-34 56,78 /90 "; line += "\r\n";
    }
    if (layout_context == "implicit-aligned") {
        line = "مرحبا "; for (int n = 0; n < 5000; ++n) line += "12-34 56,78 /90 "; line += std::string(62, 'q') + "\r\n";
    }
    if (layout_context == "implicit-isolate") {
        line = "مرحبا \u2066Latin\u2069 "; for (int n = 0; n < 5000; ++n) line += "12-34 56,78 /90 "; line += "\r\n";
    }
    if (layout_context == "implicit-latin") {
        line = "مرحبا Latin "; for (int n = 0; n < 5000; ++n) line += "12-34 56,78 /90 "; line += "\r\n";
    }
    if (layout_context == "implicit-bracket") {
        line = "مرحبا A("; for (int n = 0; n < 3000; ++n) line += "alpha beta gamma delta epsilon "; line += ") אב\r\n";
    }
    if (layout_context == "implicit-bracket-nested" || layout_context == "implicit-bracket-unicode" || layout_context == "implicit-bracket-closed") {
        line = layout_context == "implicit-bracket-nested" ? "مرحبا A([⟦" : layout_context == "implicit-bracket-unicode" ? "مرحبا A⟦" : "مرحبا A(early) ";
        for (int n = 0; n < 3000; ++n) line += "alpha beta gamma delta epsilon ";
        line += layout_context == "implicit-bracket-nested" ? "⟧]) אב\r\n" : layout_context == "implicit-bracket-unicode" ? "⟧ אב\r\n" : ") אב\r\n";
    }
    if (layout_context == "implicit-bracket-numbers") {
        line = "A אב(";
        for (int n = 0; n < 5000; ++n) line += "12-34 /56 78,90 ";
        for (int n = 0; n < 20000; ++n) line += ". ";
        line += ") Latin\r\n";
    }
    if (layout_context == "implicit-bracket-preceding-number") {
        line = "مرحبا A ١(";
        for (int n = 0; n < 3000; ++n) line += "alpha beta gamma delta epsilon ";
        line += ") אב\r\n";
    }
    std::vector<size_t> soft;
    if (prose) {
        rows.clear();
        const std::string words = "aaaaa bbbbb ccc ddd eeeee ggggggg hhhh iiiii ";
        std::string half;
        for (int n = 0; n < 4; ++n) half += words;
        size_t units = 0;
        for (int paragraph = 0; paragraph < 240; ++paragraph) {
            soft.push_back(units + half.size()); // The first half is ASCII.
            const auto block = half + "\r\n" + half + "para" + std::to_string(paragraph) + " café 🐝 e\u0301\r\n\r\n";
            glong length = 0;
            const std::unique_ptr<gunichar2, decltype(&g_free)> utf16(
                g_utf8_to_utf16(block.data(), block.size(), nullptr, &length, nullptr), g_free);
            require(bool(utf16), "Could not index authored prose fixture units");
            units += size_t(length);
            rows += block;
        }
    }
    const PointerText multiline(std::move(rows), std::move(soft)), oversized(std::move(line));
    struct Case { const char *name; const PointerText *text; GtkWrapMode wrap; };
    const std::vector<Case> cases = prose ? std::vector<Case>{{late ? "prose-late" : "prose", &multiline, GTK_WRAP_WORD_CHAR}}
        : code ? std::vector<Case>{{"code", &multiline, GTK_WRAP_WORD_CHAR}}
        : partial_only ? std::vector<Case>{{"partial", &oversized, GTK_WRAP_WORD_CHAR}}
        : std::vector<Case>{{"rows", &multiline, GTK_WRAP_NONE}, {"wrapped", &multiline, GTK_WRAP_WORD_CHAR},
                            {"partial", &oversized, GTK_WRAP_WORD_CHAR}};
    for (const auto &test : cases) {
        if (word && !partial_only && std::string_view(test.name) == "partial") continue;
        const auto &fixture = *test.text;
        std::optional<PointerText> literal;
        if (late) literal.emplace(fixture.source);
        int stock_break = -1;
        const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *profile) {
            auto *buffer = gtk_text_view_get_buffer(view);
            PointerProseArrival arrival(window, view, editor, fixture, directory / (std::string(test.name) + "-" + profile), late, continuous);
            settle_viewport();
            arrival.capture_literal();
            if (code) {
                const auto protected_string = [&] {
                    GtkTextIter first, begin, end;
                    gtk_text_buffer_get_start_iter(buffer, &first);
                    require(gtk_text_iter_forward_search(&first, "\"alpha, beta gamma delta epsilon zeta eta theta\"",
                        GTK_TEXT_SEARCH_TEXT_ONLY, &begin, &end, nullptr), "Code pointer fixture lost its quoted run");
                    gtk_text_iter_backward_char(&end);
                    GdkRectangle a, c;
                    gtk_text_view_get_iter_location(view, &begin, &a);
                    gtk_text_view_get_iter_location(view, &end, &c);
                    return a.y == c.y;
                };
                if (editor) {
                    const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
                    while (!protected_string() && g_get_monotonic_time() < deadline) {
                        if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
                    }
                }
                require(protected_string() == bool(editor),
                    "Code pointer fixture did not distinguish protected strings from native greedy wrapping");
                capture_text_view(window, view, directory / (std::string(test.name) + "-" + profile + "-initial.png"));
            }
            if (prose && (!late || !editor)) {
                const auto folded = std::lower_bound(fixture.native_source.begin(), fixture.native_source.end(), fixture.folded.front());
                require(folded != fixture.native_source.end() && *folded == fixture.folded.front(), "Prose fixture split its first declared ending");
                const auto join = int(folded - fixture.native_source.begin());
                GtkTextIter iter;
                gtk_text_buffer_get_iter_at_offset(buffer, &iter, join);
                require(gtk_text_iter_get_char(&iter) == ' ', "Projected prose did not fold its declared CRLF to a space");
                if (editor) require(editor_source_offset(editor, join).value() == fixture.folded.front()
                    && editor_source_offset(editor, join + 1).value() == fixture.folded.front() + 2,
                    "Projected space did not retain its independent CRLF source bounds");
                gtk_text_buffer_get_start_iter(buffer, &iter);
                require(gtk_text_view_forward_display_line(view, &iter), "Projected prose has no wrapped native row");
                const auto first_break = gtk_text_iter_get_offset(&iter);
                if (!editor) stock_break = first_break;
                else require(first_break != stock_break, "Balanced prose did not differ from greedy native row layout");
                const auto stem = std::string(test.name) + "-" + profile + "-initial";
                const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> result(g_key_file_new(), g_key_file_unref);
                g_key_file_set_integer(result.get(), "layout", "firstDisplayBreak", first_break);
                g_key_file_set_integer(result.get(), "layout", "declaredSoftEndings", fixture.folded.size());
                g_key_file_set_integer(result.get(), "layout", "viewportWidth", gtk_widget_get_width(GTK_WIDGET(view)));
                require(g_key_file_save_to_file(result.get(), (directory / (stem + ".ini")).c_str(), nullptr), "Could not retain prose layout proof");
                capture_text_view(window, view, directory / (stem + ".png"));
            }
            const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
            dispatch_pointer({"windowmove", xid, "200", word && partial_only ? "500" : prose ? "300" : "120"});
            const auto height = gtk_widget_get_height(GTK_WIDGET(view));
            bool word_backward = false;
            const auto directed = [&](SourceSelection range) {
                if (!word) return range;
                const auto [a, c] = std::minmax(range.anchor, range.caret);
                return word_backward ? SourceSelection{c, a} : SourceSelection{a, c};
            };
            const auto selected = [&]() -> std::optional<SourceSelection> {
                if (editor) { const auto range = editor_source_selection(editor); return range ? std::optional<SourceSelection>(directed(*range)) : std::nullopt; }
                GtkTextIter a, c;
                gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_selection_bound(buffer));
                gtk_text_buffer_get_iter_at_mark(buffer, &c, gtk_text_buffer_get_insert(buffer));
                return directed(SourceSelection{fixture.native_source.at(gtk_text_iter_get_offset(&a)),
                                       fixture.native_source.at(gtk_text_iter_get_offset(&c))});
            };
            struct Progress {
                bool active = false, backward = false, lost = false, reversed = false;
                SourceSelection start{};
                size_t previous = 0, checks = 0, marks = 0;
                void note(SourceSelection range, bool native = false) {
                    if (!active) return;
                    lost |= range.anchor != start.anchor;
                    reversed |= backward ? range.caret > previous : range.caret < previous;
                    previous = range.caret; ++checks; if (native) ++marks;
                }
            } progress;
            std::function<void()> note = [&] { if (const auto range = selected()) progress.note(*range, true); };
            const auto handler = g_signal_connect_after(buffer, "mark-set", G_CALLBACK(+[](GtkTextBuffer *, const GtkTextIter *,
                                                                                          GtkTextMark *, gpointer data) {
                (*static_cast<std::function<void()> *>(data))();
            }), &note);
            const auto disconnect = [handler](GtkTextBuffer *buffer) { g_signal_handler_disconnect(buffer, handler); };
            const std::unique_ptr<GtkTextBuffer, decltype(disconnect)> observation(buffer, disconnect);
            if (word) {
                dispatch_pointer({"windowfocus", "--sync", xid, "key", "ctrl+End", "sleep", "0.5"});
                const auto end = selected();
                require(end && end->anchor == fixture.native_source.back() && end->caret == end->anchor, "Word drag did not begin at whole-source EOF");
                if (geometry_only) {
                    std::optional<size_t> source_probe, overflow_transition;
                    if (layout_context.starts_with("implicit-bracket")) {
                        const auto close = layout_context == "implicit-bracket-unicode" ? fixture.display.rfind("⟧") : fixture.display.rfind(')'); require(close != std::string::npos, "Bracket fixture has no closing bracket");
                        source_probe = fixture.native_source.at(size_t(g_utf8_pointer_to_offset(fixture.display.c_str(), fixture.display.c_str() + close)));
                    }
                    if (layout_context == "implicit-bracket-numbers") {
                        const std::string last_numbers = "12-34 /56 78,90 ";
                        const auto digits = fixture.display.rfind(last_numbers);
                        require(digits != std::string::npos, "Numeric bracket fixture lost its digits");
                        overflow_transition = fixture.native_source.at(size_t(g_utf8_pointer_to_offset(fixture.display.c_str(), fixture.display.c_str() + digits + last_numbers.size())));
                    }
                    if (layout_context == "overflow-pop" || layout_context == "overflow-isolate-pop" || layout_context == "overflow-unwind" || layout_context == "overflow-neutral-isolate-pop" || layout_context == "overflow-isolate-post") {
                        const auto footer = fixture.display.rfind("after-overflow");
                        const std::string marker = "before-overflow-pop ";
                        const auto before = fixture.display.rfind(marker);
                        require(footer != std::string::npos && before != std::string::npos, "Overflow fixture markers are absent");
                        source_probe = fixture.native_source.at(size_t(g_utf8_pointer_to_offset(fixture.display.c_str(), fixture.display.c_str() + footer)));
                        overflow_transition = fixture.native_source.at(size_t(g_utf8_pointer_to_offset(fixture.display.c_str(), fixture.display.c_str() + before + marker.size())));
                    }
                    capture_wrapped_eof_geometry(window, view, editor, fixture, directory / (std::string("eof-") + profile), source_probe, overflow_transition, layout_context == "overflow-isolate-post" || layout_context == "implicit-bracket-numbers", physical_raster);
                    if (editor && !layout_context.empty()) require_wrapped_eof_context(directory, layout_context, raster_required);
                    return;
                }
            }
            for (bool backward : {false, true}) {
                if (word && !backward) continue;
                word_backward = backward;
                const auto stem = std::string(test.name) + "-" + profile + (backward ? "-backward" : "-forward");
                if (word) {
                    gint interval = 0; g_object_get(gtk_settings_get_default(), "gtk-double-click-time", &interval, nullptr);
                    require(interval > 0 && interval <= 2000, "Word gesture interval is outside the witness bound");
                    dispatch_pointer({"windowfocus", "--sync", xid, "mousemove", "--window", xid, "20",
                        std::to_string(height - 48), "click", "1", "sleep", std::to_string((interval + 20) / 1000.0),
                        "mousedown", "1", "sleep", "0.05", "mouseup", "1", "sleep", "0.10", "mousedown", "1", "sleep", "0.08"});
                } else {
                    dispatch_pointer({"windowfocus", "--sync", xid, "mousemove", "--window", xid, "0",
                        std::to_string(backward ? height - 16 : 8), "click", "1", "sleep", "0.5", "mousedown", "1", "sleep", "0.08"});
                }
                const auto start = selected();
                require(start && (word ? start->anchor != start->caret : start->anchor == start->caret) && (backward ? start->anchor > 0 : start->anchor == 0),
                    "Vertical gesture did not start at an independent source caret");
                progress = Progress{}; progress.active = true; progress.backward = backward;
                progress.start = *start; progress.previous = start->caret;
                const auto head_before = editor ? editor_source_offset(editor, 0).value() : 0;
                GtkTextIter end; gtk_text_buffer_get_end_iter(buffer, &end);
                const auto tail_before = editor ? editor_source_offset(editor, gtk_text_iter_get_offset(&end)).value() : fixture.native_source.back();
                size_t maximum = start->caret, minimum = start->caret, max_head = head_before, min_head = head_before;
                std::ofstream csv(directory / (stem + ".csv"));
                require(bool(csv), "Could not retain vertical pointer samples");
                csv << "us,sourceAnchor,sourceCaret,sliceHead,sliceTail,nativeAnchor,nativeCaret,viewportY\n";
                const auto began = g_get_monotonic_time(); auto next_sample = began;
                const auto observe = [&] {
                    const auto now = g_get_monotonic_time();
                    if (now < next_sample) return;
                    next_sample = now + 20 * G_TIME_SPAN_MILLISECOND;
                    if (!backward) arrival.observe(now, began, progress.marks);
                    const auto range = selected(); require(bool(range), "Vertical source selection unavailable outside native dispatch");
                    progress.note(*range);
                    maximum = std::max(maximum, range->caret); minimum = std::min(minimum, range->caret);
                    GtkTextIter a, c, last; GdkRectangle visible;
                    gtk_text_buffer_get_iter_at_mark(buffer, &a, gtk_text_buffer_get_selection_bound(buffer));
                    gtk_text_buffer_get_iter_at_mark(buffer, &c, gtk_text_buffer_get_insert(buffer));
                    gtk_text_buffer_get_end_iter(buffer, &last);
                    gtk_text_view_get_visible_rect(view, &visible);
                    const auto head = editor ? editor_source_offset(editor, 0).value() : 0;
                    const auto tail = editor ? editor_source_offset(editor, gtk_text_iter_get_offset(&last)).value() : fixture.native_source.back();
                    max_head = std::max(max_head, head); min_head = std::min(min_head, head);
                    if (editor) {
                        const auto raw = editor_source_selection(editor).value();
                        require(editor_source_offset(editor, gtk_text_iter_get_offset(&a)).value() == std::clamp(raw.anchor, head, tail)
                            && editor_source_offset(editor, gtk_text_iter_get_offset(&c)).value() == std::clamp(raw.caret, head, tail),
                            "Vertical native highlight does not clip the full directed source range");
                        GtkTextIter first; gtk_text_buffer_get_start_iter(buffer, &first);
                        int context_chars = 0;
                        while (gtk_text_iter_compare(&first, &last) < 0
                            && editor_source_offset(editor, context_chars + 1).value() == head) {
                            const auto character = gtk_text_iter_get_char(&first);
                            require(head > 0 && (character == 0x200e || character == 0x200f || character == 0x061c),
                                "Vertical fixture contains unexpected source-collapsed metadata");
                            gtk_text_iter_forward_char(&first); ++context_chars;
                        }
                        require(gtk_text_iter_get_offset(&a) >= context_chars && gtk_text_iter_get_offset(&c) >= context_chars,
                            "Vertical native selection entered its context metadata");
                        const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
                        require(text && text.get() == (arrival.projected() ? fixture : *literal).selected_bytes({head, tail}, true), "Vertical window text does not match authored source");
                        const auto native_head = std::lower_bound(fixture.native_source.begin(), fixture.native_source.end(), head);
                        require(native_head != fixture.native_source.end() && *native_head == head,
                            "Vertical window starts inside a source scalar or CRLF");
                        const auto native_caret = size_t(native_head - fixture.native_source.begin()) + gtk_text_iter_get_offset(&c) - context_chars;
                        require(native_caret < fixture.native_source.size() && fixture.native_source[native_caret] == editor_source_selection(editor)->caret,
                            "Vertical caret does not map independently to authored UTF-16");
                    }
                    csv << now - began << ',' << range->anchor << ',' << range->caret << ',' << head << ',' << tail << ','
                        << gtk_text_iter_get_offset(&a) << ',' << gtk_text_iter_get_offset(&c) << ',' << visible.y << '\n';
                };
                std::vector<std::string> motion;
                const auto steps = word && partial_only ? 3000 : (backward ? 120 : 80) * (fast ? 5 : 1);
                for (int step = 0; step < steps; ++step) {
                    if (late && !continuous && !backward && step == 150) motion.insert(motion.end(), {"sleep", "1"});
                    const auto batch = std::vector<std::string>{"mousemove", "--window", xid, "--", word ? "20" : "0",
                        std::to_string((backward ? (word && partial_only ? -400 : prose ? -200 : -100) : height + (prose ? 200 : 100)) + step % 2), "sleep", fast ? "0.01" : "0.05"};
                    motion.insert(motion.end(), batch.begin(), batch.end());
                }
                motion.insert(motion.end(), {"mouseup", "1", "sleep", "0.2"});
                dispatch_pointer(std::move(motion), observe, word && partial_only ? 38 : 8); observe(); progress.active = false;
                const auto final = selected();
                require(arrival.ready(), "Deferred metadata did not apply during the held forward gesture");
                const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> result(g_key_file_new(), g_key_file_unref);
                g_key_file_set_boolean(result.get(), "progress", "anchorLost", progress.lost);
                g_key_file_set_boolean(result.get(), "progress", "reversed", progress.reversed);
                g_key_file_set_int64(result.get(), "progress", "nativeMarks", progress.marks);
                g_key_file_set_int64(result.get(), "progress", "totalChecks", progress.checks);
                g_key_file_set_integer(result.get(), "progress", "requestedMotionIntervalMs", fast ? 10 : 50);
                g_key_file_set_integer(result.get(), "progress", "sentMotionSteps", steps);
                g_key_file_set_integer(result.get(), "progress", "requestedOutsideDistancePixels", word && partial_only ? 400 : prose ? 200 : 100);
                g_key_file_set_integer(result.get(), "progress", "requestedPauseMs", late && !continuous && !backward ? 1000 : 0);
                g_key_file_set_integer(result.get(), "progress", "requestedPauseAfterSteps", late && !continuous && !backward ? 150 : -1);
                require(g_key_file_save_to_file(result.get(), (directory / (stem + ".ini")).c_str(), nullptr),
                    "Could not retain vertical pointer progress result");
                require(final && !progress.lost && final->anchor == start->anchor, "Vertical pointer lost its original source anchor");
                require(!progress.reversed, "Vertical pointer reversed directed source progress across a rebase");
                require(progress.marks > 0, "Vertical pointer delivered no native mark notifications");
                require(backward ? final->caret == 0 && minimum == 0 : maximum > start->caret,
                    "Vertical pointer did not extend to its required source destination");
                if (editor) {
                    require(backward ? min_head == 0 && head_before > 0 : max_head > head_before && maximum > tail_before,
                        "Vertical pointer did not traverse a mounted source boundary");
                    check_text(editor, fixture.source);
                }
                capture_text_view(window, view, directory / (stem + ".png"));
                dispatch_pointer({"key", "ctrl+c"});
                require(clipboard_text(GTK_WIDGET(view)) == fixture.selected_bytes(*final, !editor),
                    "Vertical Copy did not preserve the selected source bytes or native stock endings");
                if (editor && backward) {
                    const auto raw_final = editor_source_selection(editor).value();
                    auto removed = fixture.source;
                    const auto [a, c] = std::minmax(final->anchor, final->caret);
                    removed.erase(fixture.bytes[a], fixture.bytes[c] - fixture.bytes[a]);
                    dispatch_pointer({"key", "ctrl+x"}); finish_native_gesture(GTK_WIDGET(view));
                    check_text(editor, removed);
                    require(clipboard_text(GTK_WIDGET(view)) == fixture.selected_bytes(*final), "Vertical Cut copied a clipped native range");
                    dispatch_pointer({"key", "ctrl+z"}); finish_native_gesture(GTK_WIDGET(view));
                    check_text(editor, fixture.source);
                    const auto raw_restored = editor_source_selection(editor).value();
                    require(raw_restored.anchor == raw_final.anchor && raw_restored.caret == raw_final.caret, "Cut/Undo lost raw source selection direction");
                    const auto restored = selected();
                    require(restored && restored->anchor == final->anchor && restored->caret == final->caret,
                        "Vertical Cut/Undo did not restore the directed source range");
                    settle_viewport(); capture_text_view(window, view, directory / (stem + "-undo.png"));
                }
                std::cout << stem << " anchor=" << final->anchor << " caret=" << final->caret << " marks=" << progress.marks << " checks=" << progress.checks
                    << " sliceHeads=" << min_head << ".." << max_head << '\n';
            }
        };
        auto *stock = mount_stock_view(window, fixture.display, test.wrap);
        replay(stock, nullptr, "stock");
        auto *editor = mount(window, fixture.source); editor_set_native_wrap(editor, test.wrap);
        if (code) editor_set_code_wrap(editor, true);
        if (prose) {
            editor_set_prose_wrap(editor, true);
            if (!late) {
                auto endings = prepare_prose_endings(editor_capture_source(editor), fixture.folded);
                require(bool(endings) && editor_set_prose_endings(editor, std::move(endings)), "Could not attach declared pointer paragraphs");
            }
        }
        replay(editor_text_view(editor), editor, "rust");
    }
    if (geometry_only) std::cout << "Captured native EOF rows and whole/slice shaping references\n";
    else if (word) std::cout << "Preserved backward GTK word ranges, raw source direction and Copy/Cut/Undo across source windows\n";
    else std::cout << "Preserved real GTK vertical source direction, native mapping and Copy/Cut/Undo across row and partial-line windows\n";
#else
    throw std::runtime_error("The vertical pointer witness requires GTK's X11 backend");
#endif
}
#ifdef HICK_EDITOR_GTK_MARKDOWN
void check_opening_rich(GtkWindow *window, const char *fixture, const std::filesystem::path &directory = {},
                        const char *node = nullptr, const char *helper = nullptr, bool native_keys = false) {
    std::ifstream input(fixture, std::ios::binary);
    require(bool(input), "The Blazor Markdown fixture is required");
    const std::string demo((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    std::string source = "😀 Lead $a^2$.\r\n\r\n| Item | Value |\r\n| --- | --- |\r\n| sample | 23 |\r\n\r\n";
    for (int copy = 0; copy < 128; ++copy)
        source += demo;
    source += "\r\n\r\nTail $t^2$.\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    require(editor_reveal(editor, authored_offset(source, "Item")), "Could not reach the opening table");
    const bool real_math = node && helper;
    const EquationRenderer renderer = real_math ? mathjax_renderer(node, helper) : EquationRenderer([](std::string_view formula, bool) {
        return gtk_label_new(std::string(formula).c_str());
    });
    require(editor_set_equation_renderer(editor, renderer), "Could not enable equations");
    const auto start = g_get_monotonic_time();
    require(editor_enable_table_preview(editor, true), "Could not enable tables");
    auto *opening = expect_table(editor, "Item", "23");
    require(GTK_IS_LABEL(gtk_grid_get_child_at(opening, 1, 1)),
            "The opening table did not mount before editable ranges");
    const auto first_ms = (g_get_monotonic_time() - start) / 1000;

    require(editor_reveal(editor, authored_offset(source, "Item")), "Could not reach the heading to edit it");
    GtkTextIter heading;
    gtk_text_buffer_get_iter_at_mark(native(editor), &heading, gtk_text_buffer_get_insert(native(editor)));
    const auto input_revision = editor_capture_source(editor);
    require(bool(input_revision), "Could not retain rich input revision");
    const auto edited_at = g_get_monotonic_time();
    gtk_text_buffer_begin_user_action(native(editor));
    gtk_text_buffer_insert(native(editor), &heading, "New ", 4);
    require(hick_editor_snapshot_matches(input_revision.get(), editor_snapshot(editor)), "Pending rich input published an intermediate revision");
    gtk_text_buffer_end_user_action(native(editor));
    const auto dispatch_ms = (g_get_monotonic_time() - edited_at) / 1000.0;
    require(!table_preview(view) && !editor_show_table_preview(editor),
            "A table from an obsolete snapshot survived typing");
    double keyboard_dispatch_ms = 0, key_delivery_commit_ms = 0;
    gint64 key_delivered_at = 0;
    int keyboard_events = 0;
    if (native_keys) {
#ifdef GDK_WINDOWING_X11
        require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Rich key routing witness requires X11");
        struct KeyWitness {
            GtkWidget *view;
            GtkEventController *controller = gtk_event_controller_key_new();
            int count = 0;
            gint64 delivered_at = 0;
            explicit KeyWitness(GtkWidget *view) : view(view) {
                gtk_event_controller_set_propagation_phase(controller, GTK_PHASE_CAPTURE);
                g_signal_connect(controller, "key-pressed", G_CALLBACK(+[](GtkEventControllerKey *, guint key, guint, GdkModifierType, gpointer data) -> gboolean {
                    if (key == GDK_KEY_z) {
                        auto &self = *static_cast<KeyWitness *>(data);
                        ++self.count;
                        if (!self.delivered_at) self.delivered_at = g_get_monotonic_time();
                    }
                    return FALSE;
                }), this);
                gtk_widget_add_controller(view, controller);
            }
            ~KeyWitness() { gtk_widget_remove_controller(view, controller); }
        } witness(GTK_WIDGET(view));
        const auto dispatch = [](std::vector<std::string> arguments) {
            std::vector<char *> argv;
            for (auto &arg : arguments) argv.push_back(arg.data());
            argv.push_back(nullptr); gint status = 0;
            return g_spawn_sync(nullptr, argv.data(), nullptr, G_SPAWN_SEARCH_PATH, nullptr, nullptr,
                                nullptr, nullptr, &status, nullptr) && g_spawn_check_wait_status(status, nullptr);
        };
        require(gtk_widget_grab_focus(GTK_WIDGET(view)), "Could not focus source while rich ranges were pending");
        const auto window_id = gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window)));
        const auto target_length = hick_editor_utf16_length(editor_snapshot(editor)) + 1;
        const auto keyboard_start = g_get_monotonic_time();
        require(dispatch({"xdotool", "windowfocus", "--sync", std::to_string(window_id)})
            && dispatch({"xdotool", "key", "--clearmodifiers", "z"}), "Could not deliver rich-pending X11 key");
        const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        while (hick_editor_utf16_length(editor_snapshot(editor)) != target_length && g_get_monotonic_time() < deadline) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        keyboard_dispatch_ms = (g_get_monotonic_time() - keyboard_start) / 1000.0;
        keyboard_events = witness.count;
        require(keyboard_events > 0 && hick_editor_utf16_length(editor_snapshot(editor)) == target_length,
                "The pending-rich source editor did not receive and commit its actual X11 key");
        key_delivered_at = witness.delivered_at;
        key_delivery_commit_ms = (g_get_monotonic_time() - key_delivered_at) / 1000.0;
#else
        throw std::runtime_error("Rich key routing witness requires the X11 backend");
#endif
    }
    auto *clock = gtk_widget_get_frame_clock(GTK_WIDGET(view));
    require(clock, "The staged opening editor has no frame clock");
    bool painted = false;
    const auto handler = g_signal_connect(clock, "after-paint", G_CALLBACK(+[](GdkFrameClock *, gpointer data) {
        *static_cast<bool *>(data) = true;
    }), &painted);
    gtk_widget_queue_draw(GTK_WIDGET(view));
    gdk_frame_clock_request_phase(clock, GDK_FRAME_CLOCK_PHASE_AFTER_PAINT);
    const auto paint_deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
    while (!painted && g_get_monotonic_time() < paint_deadline) {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        if (!painted) g_usleep(1000);
    }
    g_signal_handler_disconnect(clock, handler);
    require(painted, "Input did not reach a GTK paint while rich ranges were pending");
    const auto input_paint_ms = (g_get_monotonic_time() - edited_at) / 1000.0;
    const auto key_delivery_paint_ms = key_delivered_at ? (g_get_monotonic_time() - key_delivered_at) / 1000.0 : 0;
    // Expected-source construction and full-source checks are outside the input clock.
    source.insert(source.find("Item"), native_keys ? "New z" : "New ");
    check_text(editor, source);
    if (!directory.empty()) capture_text_view(window, view, directory / "input-painted.png");
    const char *edited_heading = native_keys ? "New zItem" : "New Item";
    require(editor_reveal(editor, authored_offset(source, edited_heading)), "Could not reach the current table");
    opening = expect_table(editor, edited_heading, "23");
    const auto reopened_ms = (g_get_monotonic_time() - edited_at) / 1000;
    require(GTK_IS_LABEL(gtk_grid_get_child_at(opening, 1, 1)), "A stale result upgraded the current table");
    auto *popover = table_preview(view);
    g_object_ref(popover);
    GtkTextIter caret;
    gtk_text_buffer_get_iter_at_mark(native(editor), &caret, gtk_text_buffer_get_insert(native(editor)));
    const auto position = gtk_text_iter_get_offset(&caret);
    const auto top = gtk_adjustment_get_value(editor_source_rows(editor));
    const auto source_selection = editor_source_selection(editor);
    require(source_selection.has_value(), "The staged opening source selection is unavailable");
    const auto reading_mark = [&] {
        GdkRectangle visible, glyph; GtkTextIter first;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
        gtk_text_view_get_iter_location(view, &first, &glyph);
        const auto at = editor_source_offset(editor, gtk_text_iter_get_offset(&first));
        require(bool(at), "Could not map rich-opening reading glyph");
        return std::pair{*at, std::pair{visible.x - glyph.x, visible.y - glyph.y}};
    };
    const auto before_reading = reading_mark();
    // Sample only the asynchronous upgrade wait, excluding fixture source reads and PNG writes.
    struct Heartbeat {
        gint64 last = g_get_monotonic_time();
        std::vector<double> gaps;
        guint timer = 0;
        Heartbeat() {
            timer = g_timeout_add(5, +[](gpointer data) -> gboolean {
                auto &heartbeat = *static_cast<Heartbeat *>(data);
                const auto now = g_get_monotonic_time();
                heartbeat.gaps.push_back((now - heartbeat.last) / 1000.0);
                heartbeat.last = now;
                return G_SOURCE_CONTINUE;
            }, this);
        }
        void stop() { if (timer) g_source_remove(std::exchange(timer, 0)); }
        ~Heartbeat() { stop(); }
    } heartbeat;
    const auto upgrade_start = g_get_monotonic_time();
    GtkWidget *entry = nullptr;
    const auto limit = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < limit) {
        if (auto *grid = visible_table_grid(view); grid && GTK_IS_ENTRY(gtk_grid_get_child_at(grid, 1, 1))) {
            entry = gtk_grid_get_child_at(grid, 1, 1);
            break;
        }
        if (!g_main_context_iteration(nullptr, FALSE))
            g_usleep(1000);
    }
    heartbeat.stop();
    const auto upgrade_wait_ms = (g_get_monotonic_time() - upgrade_start) / 1000.0;
    const auto exact_ms = (g_get_monotonic_time() - start) / 1000;
    require(entry && table_preview(view) == popover, "The exact reading did not upgrade the same popover");
    require(editor_text_view(editor) == view, "Rich readiness replaced the native source editor");
    if (!directory.empty()) {
        settle_viewport();
        capture_widget(window, gtk_widget_get_parent(entry), directory / "exact-table.png");
    }
    g_object_unref(popover);
    gtk_text_buffer_get_iter_at_mark(native(editor), &caret, gtk_text_buffer_get_insert(native(editor)));
    require(gtk_text_iter_get_offset(&caret) == position &&
            gtk_adjustment_get_value(editor_source_rows(editor)) == top,
            "Staged previews moved the native caret or viewport");
    const auto exact_selection = editor_source_selection(editor);
    require(exact_selection && exact_selection->anchor == source_selection->anchor
            && exact_selection->caret == source_selection->caret,
            "The exact index moved the directed source selection");
    require(reading_mark() == before_reading, "The exact index moved the native reading glyph or pixel inset");
    gtk_editable_set_text(GTK_EDITABLE(entry), "29");
    g_signal_emit_by_name(entry, "activate");
    auto changed = source;
    changed.replace(changed.find("23 |"), 2, "29");
    check_text(editor, changed);
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    check_text(editor, source);
    require(editor_reveal(editor, authored_offset(source, "Tail $t^2$.") + 7), "Could not reach the final equation");
    expect_equation(editor);
    int equation_width = 0, equation_height = 0;
    size_t equation_dark_pixels = 0;
    if (real_math) {
#if GTK_CHECK_VERSION(4, 10, 0)
        auto *contents = gtk_popover_get_child(table_preview(view));
        auto *picture = GTK_PICTURE(gtk_widget_get_first_child(contents));
        require(GTK_IS_PICTURE(picture), "The full reading did not mount a MathJax picture");
        const auto *alternative = gtk_picture_get_alternative_text(picture);
        require(alternative && std::string_view(alternative) == "t^2", "The full reading mapped the wrong MathJax equation");
        const auto deadline = g_get_monotonic_time() + 6 * G_TIME_SPAN_SECOND;
        while (!gtk_picture_get_paintable(picture) && g_get_monotonic_time() < deadline) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        require(GDK_IS_TEXTURE(gtk_picture_get_paintable(picture)), "Pending MathJax did not produce an actual equation texture");
        auto *texture = GDK_TEXTURE(gtk_picture_get_paintable(picture));
        equation_width = gdk_texture_get_width(texture); equation_height = gdk_texture_get_height(texture);
        require(equation_width > 10 && equation_height > 10 && equation_width <= 640 && equation_height <= 240,
                "Rich opening equation texture has invalid bounds");
        const std::unique_ptr<GdkTextureDownloader, decltype(&gdk_texture_downloader_free)> download(
            gdk_texture_downloader_new(texture), gdk_texture_downloader_free);
        gdk_texture_downloader_set_format(download.get(), GDK_MEMORY_R8G8B8A8);
        std::vector<uint8_t> pixels(equation_width * equation_height * 4);
        gdk_texture_downloader_download_into(download.get(), pixels.data(), equation_width * 4);
        for (size_t index = 0; index < pixels.size(); index += 4)
            if (pixels[index + 3] > 128 && pixels[index] < 100 && pixels[index + 1] < 100 && pixels[index + 2] < 100)
                ++equation_dark_pixels;
        require(equation_dark_pixels > 5, "MathJax texture contains no opaque dark formula glyphs");
        if (!directory.empty()) require(gdk_texture_save_to_png(texture, (directory / "equation-texture.png").c_str()), "Could not retain actual equation texture");
        check_text(editor, source);
#else
        throw std::runtime_error("MathJax pixel witness requires GTK 4.10 headers");
#endif
    } else require(std::string_view(gtk_label_get_text(GTK_LABEL(gtk_popover_get_child(table_preview(view))))) == "t^2",
                   "The full reading lost the distant equation");
    require(editor_reveal(editor, authored_offset(source, "Tail $t^2$.") + 10), "Could not reach text beside the rendered equation");
    require(!editor_show_equation_preview(editor), "The source position after the equation still mapped inside it");
    gtk_text_buffer_begin_user_action(native(editor));
    g_signal_emit_by_name(view, "insert-at-cursor", "!");
    gtk_text_buffer_end_user_action(native(editor));
    auto adjacent = source; adjacent.insert(adjacent.find("Tail $t^2$.") + 10, "!");
    check_text(editor, adjacent);
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Adjacent equation edit Undo was unavailable");
    check_text(editor, source);
    if (!directory.empty()) {
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
        const auto number = [&](const char *key, double value) { g_key_file_set_double(receipt.get(), "opening", key, value); };
        g_key_file_set_string(receipt.get(), "opening", "equationRenderer", real_math ? "mathjax" : "label-range-probe");
        number("equationWidth", equation_width); number("equationHeight", equation_height); number("equationOpaqueDarkPixels", equation_dark_pixels);
        g_key_file_set_boolean(receipt.get(), "opening", "atomicInputRevision", TRUE);
        g_key_file_set_boolean(receipt.get(), "opening", "nativeX11KeyboardInput", native_keys);
        g_key_file_set_boolean(receipt.get(), "opening", "nativeReadingPreserved", TRUE);
        g_key_file_set_boolean(receipt.get(), "opening", "adjacentEquationEditUndo", TRUE);
        number("sourceBytes", source.size()); number("openingMs", first_ms); number("reopenedMs", reopened_ms);
        number("exactMs", exact_ms); number("inputDispatchMs", dispatch_ms); number("x11KeyDispatchMs", keyboard_dispatch_ms); number("x11KeyEvents", keyboard_events); number("keyDeliveryCommitMs", key_delivery_commit_ms); number("keyDeliveryPaintMs", key_delivery_paint_ms); number("inputPaintMs", input_paint_ms);
        number("upgradeWaitMs", upgrade_wait_ms); number("heartbeatCount", heartbeat.gaps.size());
        if (!heartbeat.gaps.empty()) {
            g_key_file_set_double_list(receipt.get(), "opening", "heartbeatGapsMs", heartbeat.gaps.data(), heartbeat.gaps.size());
            number("heartbeatMaximumMs", *std::max_element(heartbeat.gaps.begin(), heartbeat.gaps.end()));
        }
        const std::unique_ptr<gchar, decltype(&g_free)> hash(g_compute_checksum_for_data(G_CHECKSUM_SHA256,
            reinterpret_cast<const guchar *>(source.data()), source.size()), g_free);
        g_key_file_set_string(receipt.get(), "opening", "sourceSha256", hash.get());
        g_key_file_set_string(receipt.get(), "opening", "nativeControl", std::to_string(reinterpret_cast<uintptr_t>(view)).c_str());
        g_key_file_set_boolean(receipt.get(), "opening", "openingReadOnly", TRUE);
        g_key_file_set_boolean(receipt.get(), "opening", "sourceAndSelectionPreserved", TRUE);
        require(g_key_file_save_to_file(receipt.get(), (directory / "opening.ini").c_str(), nullptr),
                "Could not retain the staged GTK opening measurements");
    }
    std::cout << source.size() << " bytes: opened a read-only table at " << first_ms
              << " ms, reopened the edited heading in " << reopened_ms
              << " ms, then upgraded the same popover at " << exact_ms << " ms\n";
}
#endif

#if !defined(HICK_EDITOR_GTK_MARKDOWN) && !defined(HICK_EDITOR_GTK_COLLABORATION)
void check_plain_editor(GtkWindow *window) {
    const std::string source = "one 😀\r\nsecond café e\u0301\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    const auto revision = editor_capture_source(editor);
    require(bool(revision), "Could not capture plain source revision");
    const auto selection = editor_source_selection(editor);
    bool called = false;
    require(!create_collaborative_editor(123), "Plain host created a Yrs replica");
    require(!editor_enable_table_preview(editor, true) && !editor_show_table_preview(editor),
            "Plain host enabled unavailable Markdown tables");
    require(!editor_set_equation_renderer(editor, [&](std::string_view, bool) {
        called = true; return gtk_label_new("unavailable");
    }) && !editor_show_equation_preview(editor) && !mathjax_renderer("node", "helper"),
            "Plain host enabled unavailable equations");
    require(!editor_on_local_update(editor, [&](auto) { called = true; }) &&
            !editor_on_local_caret(editor, [&](auto) { called = true; }) &&
            !editor_state_vector(editor) && !editor_update_since(editor, {}) &&
            !editor_replica_actor(editor) && editor_apply_update(editor, {}) == ReplicaUpdate::Refused,
            "Plain host exposed unavailable replica state");
    const auto after = editor_source_selection(editor);
    require(!called && selection && after && selection->anchor == after->anchor && selection->caret == after->caret &&
            hick_editor_snapshot_matches(revision.get(), editor_snapshot(editor)) && gtk_text_view_get_editable(view),
            "Unavailable capability disturbed readable editable source");
    check_text(editor, source);
    g_signal_emit_by_name(view, "insert-at-cursor", "ok");
    check_text(editor, "ok" + source);
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Plain native Undo was unavailable");
    check_text(editor, source);
    g_signal_emit_by_name(view, "select-all", TRUE);
    g_signal_emit_by_name(view, "copy-clipboard");
    require(clipboard_text(editor) == source, "Plain source Copy lost Unicode or CRLF");
    std::cout << "Plain GTK host refused unavailable capabilities and retained native input, Undo and exact source Copy\n";
}
#endif

void check_document_coordinates(GtkWindow *window) {
    std::string source;
    for (int row = 0; row < 200000; ++row) source += "α🐝\r\n";
    auto *editor = mount(window, source);
    const auto old = editor_capture_source(editor);
    require(!editor_capture_document_coordinates(editor), "Cold document coordinates blocked until ready");
    // Do not pump GTK between the cold request and edit: the old worker's
    // completion cannot attach until the published source has changed.
    g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "Z");
    const auto current = editor_capture_source(editor);
    require(!hick_editor_snapshot_matches(old.get(), current.get()), "Coordinate race did not change source");
    const auto selection = editor_source_selection(editor).value();
    DocumentCoordinates coordinates(nullptr, hick_editor_projection_close);
    const auto deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    do {
        coordinates = editor_capture_document_coordinates(editor);
        if (!coordinates) { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
    } while (!coordinates && g_get_monotonic_time() < deadline);
    require(coordinates && hick_editor_projection_matches(coordinates.get(), current.get())
        && !hick_editor_projection_matches(coordinates.get(), old.get()), "Stale document coordinates attached to edited source");
    require(hick_editor_projection_length(coordinates.get()) == 600001, "Whole-source coordinate length used the mounted window");
    for (size_t row : {size_t(0), size_t(99999), size_t(199999)}) {
        size_t mapped = 0;
        require(hick_editor_projection_to_utf16(coordinates.get(), 1 + row * 3, &mapped) == HICK_EDITOR_OK && mapped == 1 + row * 5,
                "Offscreen document scalar mapped to the wrong source row");
        require(hick_editor_projection_from_utf16(coordinates.get(), 1 + row * 5, &mapped) == HICK_EDITOR_OK && mapped == 1 + row * 3,
                "Offscreen source row mapped to the wrong document scalar");
    }
    size_t mapped = 71;
    require(hick_editor_projection_from_utf16(coordinates.get(), 5, &mapped) == HICK_EDITOR_INVALID && mapped == 71,
            "CRLF interior acquired a document coordinate");
    const auto after = editor_source_selection(editor).value();
    require(selection.anchor == after.anchor && selection.caret == after.caret, "Coordinate admission moved source selection");
    check_text(editor, "Z" + source);
    gtk_text_buffer_begin_user_action(native(editor));
    require(!editor_capture_document_coordinates(editor), "Unfinished native action exposed document coordinates");
    gtk_text_buffer_end_user_action(native(editor));
    g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "!");
    const auto latest = editor_capture_source(editor);
    DocumentCoordinates refreshed(nullptr, hick_editor_projection_close);
    const auto refresh_deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    do {
        refreshed = editor_capture_document_coordinates(editor);
        if (!refreshed) { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
    } while (!refreshed && g_get_monotonic_time() < refresh_deadline);
    require(refreshed && hick_editor_projection_matches(refreshed.get(), latest.get())
        && !hick_editor_projection_matches(coordinates.get(), latest.get())
        && hick_editor_projection_matches(coordinates.get(), current.get()), "Retained coordinates crossed source revisions");
    require(hick_editor_projection_length(coordinates.get()) == 600001
        && hick_editor_projection_length(refreshed.get()) == 600002, "Retained coordinate lifetime lost its source");
    check_text(editor, "Z!" + source);
    std::cout << "Verified worker-prepared whole-document coordinates, busy capture, retained lifetime and stale-source rejection across 200000 Unicode CRLF rows\n";
}

void check_document_coordinate_notifications(GtkWindow *window) {
    std::string source;
    for (int row = 0; row < 200000; ++row) source += "α🐝\r\n";
    auto *editor = mount(window, source);
    bool registering = true;
    unsigned notifications = 0;
    editor_on_document_coordinates(editor, [&] {
        require(!registering && g_main_context_is_owner(g_main_context_default()), "Coordinate notification escaped GTK admission");
        auto index = editor_capture_document_coordinates(editor);
        require(index && hick_editor_projection_matches(index.get(), editor_snapshot(editor)), "Coordinate subscriber received an obsolete source");
        ++notifications;
    });
    registering = false;
    require(notifications == 0, "Coordinate registration invoked its subscriber synchronously");
    for (int n = 0; n < 8; ++n) editor_capture_document_coordinates(editor);
    // A completion cannot run on GTK before this edit; stale work must not notify.
    g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "Z");
    const auto deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    while (!notifications && g_get_monotonic_time() < deadline) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(notifications == 1, "Coalesced coordinate requests did not notify exactly once for current source");
    editor_on_document_coordinates(editor, {});
    g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "!");
    const auto unsubscribed_deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    DocumentCoordinates after(nullptr, hick_editor_projection_close);
    do {
        while (g_main_context_iteration(nullptr, FALSE)) {}
        after = editor_capture_document_coordinates(editor);
        if (!after) g_usleep(1000);
    } while (!after && g_get_monotonic_time() < unsubscribed_deadline);
    require(after && notifications == 1, "Unsubscribed coordinate observer received a completion");
    check_text(editor, "Z!" + source);

    editor = mount(window, "α🐝\r\n");
    GWeakRef root; g_weak_ref_init(&root, G_OBJECT(editor));
    bool closed = false;
    DocumentCoordinates retained(nullptr, hick_editor_projection_close);
    editor_on_document_coordinates(editor, [&] {
        retained = editor_capture_document_coordinates(editor);
        require(bool(retained), "Closing coordinate subscriber received no index");
        gtk_window_set_child(window, nullptr);
        closed = true;
    });
    const auto close_deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    while (!closed && g_get_monotonic_time() < close_deadline) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const auto alive = [&] {
        auto *value = g_weak_ref_get(&root);
        if (value) g_object_unref(value);
        return value != nullptr;
    };
    const auto release_deadline = g_get_monotonic_time() + 2 * G_TIME_SPAN_SECOND;
    while (alive() && g_get_monotonic_time() < release_deadline) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const bool released = !alive();
    g_weak_ref_clear(&root);
    require(closed && released && retained && hick_editor_projection_length(retained.get()) == 3,
            "Coordinate callback could not safely release its editor and retain the index");
    std::cout << "Verified GTK coordinate readiness notification, request coalescing, unsubscribe and close from subscriber\n";
}

void check_plain_atomic_actions(GtkWindow *window, const std::filesystem::path &directory) {
    require(std::filesystem::create_directory(directory), "Supply a new atomic-action directory");
    const std::string original = "A🐝\r\nB";
    auto *editor = mount(window, original); auto *view = editor_text_view(editor); auto *buffer = native(editor);
    const auto before = editor_capture_source(editor);
    GtkTextIter first, last;
    gtk_text_buffer_get_iter_at_offset(buffer, &first, 1); gtk_text_buffer_get_iter_at_offset(buffer, &last, 2);
    gtk_text_buffer_select_range(buffer, &first, &last);
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
    require(hick_editor_snapshot_matches(before.get(), editor_snapshot(editor)) && !editor_capture_source(editor),
        "Selection deletion escaped its pending native action");
    gtk_text_buffer_insert_at_cursor(buffer, "👝", -1);
    require(hick_editor_snapshot_matches(before.get(), editor_snapshot(editor)), "Selection insertion published before commit");
    gtk_text_buffer_end_user_action(buffer);
    check_text(editor, "A👝\r\nB");
    HickEditorRange removed{}, inserted{};
    require(hick_editor_snapshot_change(editor_snapshot(editor), before.get(), &removed, &inserted) == HICK_EDITOR_OK
        && removed.start == 1 && removed.end == 5 && inserted.start == 1 && inserted.end == 5,
        "Grouped selected replacement did not publish one exact source receipt");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "replacement.png");
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Grouped replacement Undo unavailable");
    check_text(editor, original);
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr), "Grouped replacement Redo unavailable");
    check_text(editor, "A👝\r\nB");
    for (int refusal : {0, 1, 2}) {
        editor = mount(window, original); view = editor_text_view(editor); buffer = native(editor);
        const auto source = editor_capture_source(editor); const auto selected = editor_source_selection(editor).value();
        gtk_text_buffer_begin_user_action(buffer);
        gtk_text_buffer_get_iter_at_offset(buffer, &first, 1); gtk_text_buffer_get_iter_at_offset(buffer, &last, 2);
        gtk_text_buffer_delete(buffer, &first, &last);
        if (refusal < 2) gtk_text_view_set_editable(view, FALSE);
        if (refusal == 1) g_signal_emit_by_name(view, "insert-at-cursor", "x");
        if (refusal == 2) {
            const std::string oversized(32769, 'x');
            gtk_text_buffer_insert_at_cursor(buffer, oversized.data(), oversized.size());
        }
        gtk_text_buffer_end_user_action(buffer);
        check_text(editor, original);
        const auto after = editor_source_selection(editor).value();
        require(hick_editor_snapshot_matches(source.get(), editor_snapshot(editor)) && selected.anchor == after.anchor
            && selected.caret == after.caret && bool(gtk_text_view_get_editable(view)) == (refusal == 2),
            "Refused native action changed published revision, selection or editability");
        capture_ready_frame(window, GTK_WIDGET(view), directory / (refusal == 0 ? "refused-commit.png" : refusal == 1 ? "refused-signal.png" : "refused-oversize.png"));
    }
    editor = mount(window, "abcdef\r\n"); buffer = native(editor);
    const auto disjoint = editor_capture_source(editor);
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_get_start_iter(buffer, &first); gtk_text_buffer_insert(buffer, &first, "X", 1);
    gtk_text_buffer_get_end_iter(buffer, &last); gtk_text_buffer_insert(buffer, &last, "Y", 1);
    check_text(editor, "abcdef\r\n");
    gtk_text_buffer_end_user_action(buffer);
    check_text(editor, "Xabcdef\r\nY");
    require(hick_editor_snapshot_change(editor_snapshot(editor), disjoint.get(), &removed, &inserted) == HICK_EDITOR_OK
        && removed.start == 0 && removed.end == 8 && inserted.start == 0 && inserted.end == 10,
        "Disjoint native edits lost their common source envelope");
    std::string large;
    for (int row = 0; row < 1200; ++row) large += std::string(70, 'a') + "\r\n";
    editor = mount(window, large); buffer = native(editor);
    const auto wide = editor_capture_source(editor);
    gtk_text_buffer_begin_user_action(buffer);
    gtk_text_buffer_get_start_iter(buffer, &first); gtk_text_buffer_insert(buffer, &first, "X", 1);
    require(editor_reveal(editor, hick_editor_utf16_length(wide.get()) + 1), "Could not reveal wide action tail");
    g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "Y");
    check_text(editor, large);
    gtk_text_buffer_end_user_action(buffer);
    check_text(editor, "X" + large + "Y");
    removed = {71,72}; inserted = {81,82};
    require(hick_editor_snapshot_change(editor_snapshot(editor), wide.get(), &removed, &inserted) == HICK_EDITOR_INVALID
        && removed.start == 71 && removed.end == 72 && inserted.start == 81 && inserted.end == 82,
        "Wide atomic restore invented a replacement receipt");
    require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(editor)), "text.undo", nullptr), "Wide action Undo unavailable");
    check_text(editor, large);
    capture_ready_frame(window, GTK_WIDGET(editor_text_view(editor)), directory / "wide-undo.png");
    uint32_t random = 0x6849636b;
    const auto next = [&]() { random = random * 1664525u + 1013904223u; return random; };
    const std::vector<std::string> insertions = {"x", "🐝", "e\u0301", "αβ"};
    std::ofstream corpus(directory / "mixed.csv");
    corpus << "action,operations,beforeBytes,afterBytes,removedStart,removedEnd,insertedStart,insertedEnd\n";
    for (unsigned action = 0; action < 48; ++action) {
        const std::string initial = "α🐝e\u0301\r\nsecond\r\nthird\nlast";
        editor = mount(window, initial); buffer = native(editor);
        const auto retained = editor_capture_source(editor);
        auto expected = initial;
        gtk_text_buffer_begin_user_action(buffer);
        for (unsigned operation = 0; operation < 7; ++operation) {
            // GTK projects each CRLF pair to one scalar. Derive offsets without
            // using the adapter's boundary vector or the Rust coordinate API.
            std::vector<size_t> offsets{0};
            for (size_t at = 0; at < expected.size();) {
                if (expected[at] == '\r' && at + 1 < expected.size() && expected[at + 1] == '\n') at += 2;
                else at = size_t(g_utf8_next_char(expected.data() + at) - expected.data());
                offsets.push_back(at);
            }
            const auto length = offsets.size() - 1;
            auto from = size_t(next()) % (length + 1), to = size_t(next()) % (length + 1);
            if (from > to) std::swap(from, to);
            if (operation % 3 == 0) to = from;
            const auto replacement = operation == 6 ? std::string("#") : insertions[next() % insertions.size()];
            gtk_text_buffer_get_iter_at_offset(buffer, &first, int(from));
            gtk_text_buffer_get_iter_at_offset(buffer, &last, int(to));
            gtk_text_buffer_delete(buffer, &first, &last);
            gtk_text_buffer_insert(buffer, &first, replacement.data(), replacement.size());
            expected.replace(offsets[from], offsets[to] - offsets[from], replacement);
            require(hick_editor_snapshot_matches(retained.get(), editor_snapshot(editor)),
                    "Mixed native draft published source before its action ended");
        }
        gtk_text_buffer_end_user_action(buffer);
        check_text(editor, expected);
        require(hick_editor_snapshot_change(editor_snapshot(editor), retained.get(), &removed, &inserted) == HICK_EDITOR_OK,
                "Mixed native action lost its direct receipt");
        require(removed.start <= removed.end && removed.end <= initial.size()
            && inserted.start <= inserted.end && inserted.end <= expected.size()
            && removed.start == inserted.start
            && initial.substr(0, removed.start) + expected.substr(inserted.start, inserted.end - inserted.start)
                + initial.substr(removed.end) == expected,
                "Mixed native receipt did not reconstruct the exact source");
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(editor)), "text.undo", nullptr), "Mixed action Undo unavailable");
        check_text(editor, initial);
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(editor)), "text.redo", nullptr), "Mixed action Redo unavailable");
        check_text(editor, expected);
        corpus << action << ",7," << initial.size() << ',' << expected.size() << ',' << removed.start << ',' << removed.end
            << ',' << inserted.start << ',' << inserted.end << '\n';
    }
    require(bool(corpus), "Could not retain mixed-action corpus receipt");
    capture_ready_frame(window, GTK_WIDGET(editor_text_view(editor)), directory / "mixed-redo.png");
    std::ofstream receipt(directory / "atomic.txt");
    receipt << "selectionReplacement=1\nmidActionSourceStable=1\nrefusedSignal=1\nrefusedOversize=1\nrefusedCommit=1\ndisjointEnvelope=1\nwideRestore=1\nwideUndo=1\nmixedActions=48\nmixedOperations=336\n";
    require(bool(receipt), "Could not retain atomic-action receipt");
}

#ifdef HICK_EDITOR_GTK_ROOMS
// Markers coordinate replay phases only; document and presence cross the real
// WebSocket server. Keep pumping this process's own GTK context while waiting.
void await_room_marker(const std::filesystem::path &directory, const char *name) {
    const auto limit = g_get_monotonic_time() + 40 * G_TIME_SPAN_SECOND;
    while (g_get_monotonic_time() < limit) {
        if (std::filesystem::is_regular_file(directory / name)) return;
        if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(2000);
    }
    throw std::runtime_error(std::string("Timed out waiting for peer process phase: ") + name);
}

void check_room_process(bool first, const char *endpoint, const std::filesystem::path &markers) {
    auto *window = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(window, 800, 500);
    auto *editor = mount_widget(window, create_collaborative_editor(first ? 10001 : 10002));
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    require(editor_join_room(editor, endpoint), "Independent GTK process could not join room");
    require(!gtk_text_view_get_editable(view), "Independent GTK process edited before admission");
    await_room(editor, editor);
    const std::string initial = "one 😀\r\nsecond line\r\n";
    const std::string merged = "Offline one 😀\r\nsecond line!\r\n";
    const std::string undone = "one 😀\r\nsecond line!\r\n";
    const std::string final_source = "Offline one 😀\r\nsecond line\r\n";
    await_text(editor, initial);
    if (first) {
        select_emoji(editor, 4);
        await_room_marker(markers, "second-ready");
        room_marker(markers, "cut-socket");
        await_offline(editor);
        require(gtk_text_view_get_editable(view), "Disconnected process lost its editable draft");
        require(editor_reveal(editor, 0), "Could not reveal independent offline insertion");
        g_signal_emit_by_name(view, "insert-at-cursor", "Offline ");
        finish_native_gesture(editor);
        select_emoji(editor, 12);
        check_text(editor, "Offline " + initial);
        GtkTextIter reading;
        gtk_text_buffer_get_iter_at_mark(buffer, &reading, gtk_text_buffer_get_insert(buffer));
        auto *mark = gtk_text_buffer_create_mark(buffer, nullptr, &reading, TRUE);
        const auto mark_offset = [&] {
            GtkTextIter at;
            gtk_text_buffer_get_iter_at_mark(buffer, &at, mark);
            return gtk_text_iter_get_offset(&at);
        };
        room_marker(markers, "offline-selected");
        await_room_marker(markers, "online-edited");
        require(gtk_text_buffer_get_has_selection(buffer), "Other process cleared the offline selection");
        room_marker(markers, "offline-edits");
        await_text(editor, merged);
        await_room(editor, editor);
        const auto retained = editor_source_selection(editor);
        require(retained && retained->anchor == 14 && retained->caret == 12 && mark_offset() == 12,
                "Independent reconnect changed source selection or native reading mark");
        await_room_marker(markers, "merge-observed");
        settle_viewport();
        capture_text_view(window, view, markers / "first-merged.png");
        gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
        await_text(editor, undone);
        require(mark_offset() == 4, "Independent local Undo lost the native reading mark");
        room_marker(markers, "undone");
        await_room_marker(markers, "undo-observed");
        gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr);
        await_text(editor, merged);
        require(mark_offset() == 12, "Independent local Redo lost the native reading mark");
        room_marker(markers, "redone");
        await_room_marker(markers, "redo-observed");
        const auto end = hick_editor_utf16_length(editor_snapshot(editor)) - 2;
        require(editor_reveal(editor, end), "Could not reveal independent final deletion");
        GtkTextIter bang, after;
        gtk_text_buffer_get_iter_at_mark(buffer, &after, gtk_text_buffer_get_insert(buffer));
        bang = after;
        require(gtk_text_iter_backward_char(&bang) && gtk_text_iter_get_char(&bang) == '!',
                "Independent final edit was not a delete-only edit");
        gtk_text_buffer_delete(buffer, &bang, &after);
        check_text(editor, final_source);
        require(editor_request_room_close(editor) && editor_room_state(editor) == RoomState::Closing,
                "Independent process did not enter confirmation wait after accepting close");
        require(!gtk_text_view_get_editable(view), "Independent closing process remained editable");
        const auto limit = g_get_monotonic_time() + 12 * G_TIME_SPAN_SECOND;
        while (editor_room_state(editor) == RoomState::Closing && g_get_monotonic_time() < limit) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(2000);
        }
        require(editor_room_state(editor) == RoomState::Closed, "Independent final deletion was not confirmed");
        room_marker(markers, "first-closed");
    } else {
        await_peer_selection(editor, 10001, SourceSelection{6, 4});
        room_marker(markers, "second-ready");
        await_room_marker(markers, "offline-selected");
        require(editor_reveal(editor, hick_editor_utf16_length(editor_snapshot(editor)) - 2),
                "Could not reveal independent online insertion");
        g_signal_emit_by_name(view, "insert-at-cursor", "!");
        await_text(editor, undone);
        room_marker(markers, "online-edited");
        await_text(editor, merged);
        await_peer_selection(editor, 10001, SourceSelection{14, 12});
        settle_viewport();
        capture_text_view(window, view, markers / "second-merged.png");
        room_marker(markers, "merge-observed");
        await_room_marker(markers, "undone");
        await_text(editor, undone);
        await_peer_selection(editor, 10001, SourceSelection{6, 4});
        room_marker(markers, "undo-observed");
        await_room_marker(markers, "redone");
        await_text(editor, merged);
        await_peer_selection(editor, 10001, SourceSelection{14, 12});
        room_marker(markers, "redo-observed");
        await_room_marker(markers, "first-closed");
        await_text(editor, final_source);
        await_peer_selection(editor, 10001, std::nullopt);
        settle_viewport();
        capture_text_view(window, view, markers / "second-final.png");
        require(editor_request_room_close(editor), "Converged independent observer refused close");
        const auto limit = g_get_monotonic_time() + 12 * G_TIME_SPAN_SECOND;
        while (editor_room_state(editor) == RoomState::Closing && g_get_monotonic_time() < limit) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(2000);
        }
        require(editor_room_state(editor) == RoomState::Closed, "Independent observer closed before confirmation");
    }
    gtk_window_destroy(window);
    std::cout << "Independent GTK process " << (first ? 10001 : 10002)
              << " verified real-room edits, presence, local history and confirmed source\n";
}

#endif

bool read_primary_process(const std::filesystem::path &destination, const std::string &profile = {}) {
    const auto executable = std::filesystem::absolute(g_get_prgname()).string();
    const std::unique_ptr<GSubprocess, decltype(&g_object_unref)> child(
        g_subprocess_new(G_SUBPROCESS_FLAGS_NONE, nullptr, executable.c_str(), profile.empty() ? "--primary-reader" : "--primary-export-case", destination.c_str(), profile.empty() ? nullptr : profile.c_str(), nullptr), g_object_unref);
    require(bool(child), "Could not launch independent PRIMARY reader");
    struct Completion { bool done = false, waited = false; } completion;
    g_subprocess_wait_async(child.get(), nullptr, +[](GObject *object, GAsyncResult *result, gpointer data) {
        auto &completion = *static_cast<Completion *>(data);
        completion.waited = g_subprocess_wait_finish(G_SUBPROCESS(object), result, nullptr); completion.done = true;
    }, &completion);
    const auto deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    bool timed_out = false;
    while (!completion.done) {
        if (!timed_out && g_get_monotonic_time() >= deadline) { timed_out = true; g_subprocess_force_exit(child.get()); }
        while (g_main_context_iteration(nullptr, FALSE)) {}
        if (!completion.done) g_usleep(1000);
    }
    const bool success = !timed_out && completion.waited && g_subprocess_get_successful(child.get());
    require(!profile.empty() || success, "Independent PRIMARY reader failed");
    return success;
}

void check_primary_export(GtkWindow *window, const std::filesystem::path &directory, std::string_view profile) {
#ifdef GDK_WINDOWING_X11
    require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "PRIMARY export replay requires owned X11");
    bool exports_match = true, found = false;
    for (bool wide : {false, true}) for (bool embedded : {false, true}) for (bool read_only : {false, true}) {
        const auto stem = std::string(wide ? "wide-" : "rows-") + (embedded ? "embedded" : "stock") + (read_only ? "-readonly" : "-editable");
        if (profile != stem) continue;
        found = true;
        std::string source;
        for (int row = 0; row < 1200; ++row) source += "row café 🐝 e\u0301 0123456789" + std::string(wide ? " " : "\r\n");
        const auto expected = embedded ? source : PointerText(source).display;
        GtkWidget *editor = nullptr;
        GtkTextView *view;
        if (embedded) { editor = mount(window, source); view = editor_text_view(editor); }
        else {
            view = GTK_TEXT_VIEW(gtk_text_view_new());
            const auto normalized = PointerText(source).display;
            gtk_text_buffer_set_text(gtk_text_view_get_buffer(view), normalized.data(), int(normalized.size()));
            gtk_text_buffer_set_enable_undo(gtk_text_view_get_buffer(view), TRUE);
            gtk_window_set_child(window, GTK_WIDGET(view)); gtk_window_present(window);
        }
        if (embedded) editor_set_native_wrap(editor, wide ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE);
        else gtk_text_view_set_wrap_mode(view, wide ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE);
        gtk_text_view_set_editable(view, !read_only); settle_viewport();
        const std::string sentinel = "ordinary clipboard remains separate 🐝";
        gdk_clipboard_set_text(gtk_widget_get_clipboard(GTK_WIDGET(view)), sentinel.c_str());
        const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
        dispatch_pointer({"windowfocus", "--sync", xid, "key", "ctrl+End"});
        finish_native_gesture(GTK_WIDGET(view));
        dispatch_pointer({"key", "ctrl+a", "sleep", "0.15"});
        settle_viewport();
        const auto actual = clipboard_text(GTK_WIDGET(view), true);
        std::ofstream(directory / (stem + "-actual.txt"), std::ios::binary) << actual;
        std::ofstream(directory / (stem + "-expected.txt"), std::ios::binary) << expected;
        read_primary_process(directory / (stem + "-external.txt"));
        std::ifstream input(directory / (stem + "-external.txt"), std::ios::binary);
        const std::string external((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        require(external == actual, "Independent PRIMARY reader differs from the local native provider");
        std::ofstream receipt(directory / (stem + ".ini"));
        receipt << "externalMatches=1\n";
        receipt << "expectedBytes=" << expected.size() << "\nactualBytes=" << actual.size()
                << "\nexact=" << (actual == expected) << '\n';
        if (embedded) {
            const auto selected = editor_source_selection(editor);
            require(bool(selected), "PRIMARY source selection unavailable");
            receipt << "anchor=" << selected->anchor << "\ncaret=" << selected->caret << '\n';
            require(selected->anchor == hick_editor_utf16_length(editor_snapshot(editor)) && selected->caret == 0,
                    "PRIMARY fixture did not select the logical whole source");
            check_text(editor, source);
        } else {
            auto *buffer = gtk_text_view_get_buffer(view); GtkTextIter anchor, caret;
            gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
            gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
            receipt << "anchor=" << gtk_text_iter_get_offset(&anchor) << "\ncaret=" << gtk_text_iter_get_offset(&caret) << '\n';
            require(gtk_text_iter_get_offset(&anchor) == gtk_text_buffer_get_char_count(buffer) && gtk_text_iter_get_offset(&caret) == 0,
                    "Stock PRIMARY fixture did not select the native whole source");
        }
        require(clipboard_text(GTK_WIDGET(view)) == sentinel, "PRIMARY selection changed the ordinary clipboard");
        capture_text_view(window, view, directory / (stem + ".png"));
        exports_match = exports_match && actual == expected;
        auto *primary = gtk_widget_get_primary_clipboard(GTK_WIDGET(view));
        const std::unique_ptr<GdkContentProvider, decltype(&g_object_unref)> retained(
            GDK_CONTENT_PROVIDER(g_object_ref(gdk_clipboard_get_content(primary))), g_object_unref);
        const auto expect_text = [&](const std::string &text) {
            if (embedded) check_text(editor, text);
            else {
                auto *buffer = gtk_text_view_get_buffer(view); GtkTextIter first, last;
                gtk_text_buffer_get_bounds(buffer, &first, &last);
                const std::unique_ptr<char, decltype(&g_free)> value(gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
                require(text == value.get(), "Stock PRIMARY source-change history differs");
            }
        };
        dispatch_pointer({"key", "x", "sleep", "0.15"}); settle_viewport();
        expect_text(read_only ? expected : "x");
        if (!read_only) {
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "PRIMARY insertion Undo unavailable");
            settle_viewport(); expect_text("");
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "PRIMARY selection-deletion Undo unavailable");
            settle_viewport(); expect_text(expected);
            receipt << "historyStates=x,empty,original\n";
        }
        require(clipboard_text(GTK_WIDGET(view), true) == expected, "PRIMARY did not follow the restored source selection");
        receipt << "sourcePermissionAndHistory=1\n";
        gdk_clipboard_set_text(primary, "foreign PRIMARY owner"); finish_native_gesture(GTK_WIDGET(view)); settle_viewport();
        require(clipboard_text(GTK_WIDGET(view), true) == "foreign PRIMARY owner", "Editor reclaimed PRIMARY after ownership loss");
        if (embedded) {
            const auto collapsed = editor_source_selection(editor);
            require(collapsed && collapsed->anchor == 0 && collapsed->caret == 0, "PRIMARY ownership loss did not collapse at the logical caret");
            check_text(editor, source);
        } else require(!gtk_text_buffer_get_has_selection(gtk_text_view_get_buffer(view)), "Stock PRIMARY ownership loss retained selection");
        receipt << "ownershipLostWithoutReclaim=1\n";
        gtk_window_set_child(window, nullptr); finish_native_gesture(GTK_WIDGET(window)); settle_viewport();
        if (embedded) {
            GValue value = G_VALUE_INIT; g_value_init(&value, G_TYPE_STRING);
            const bool read = gdk_content_provider_get_value(retained.get(), &value, nullptr);
            const bool exact = read && g_value_get_string(&value) && expected == g_value_get_string(&value);
            g_value_unset(&value);
            require(exact, "Retained source provider changed after ownership loss or widget teardown");
            receipt << "retainedSnapshotAfterTeardown=1\n";
        }
        gdk_clipboard_set_content(gtk_widget_get_primary_clipboard(GTK_WIDGET(window)), nullptr);
        finish_native_gesture(GTK_WIDGET(window)); settle_viewport();
    }
    require(found, "Unknown PRIMARY export profile");
    require(exports_match, "PRIMARY exports only part of the logical source; inspect per-profile actual and expected bytes");
#else
    throw std::runtime_error("PRIMARY export replay requires owned X11");
#endif
}

void check_primary_gestures(GtkWindow *window, const std::filesystem::path &directory) {
    const std::string source = "one 😀\r\nsecond line\r\n";
    for (const bool embedded : {false, true}) {
        for (const bool boundary : {false, true}) {
            int lost = 0;
            for (int trial = 0; trial < 30; ++trial) {
                GtkWidget *editor = nullptr;
                GtkTextView *view;
                if (embedded) {
                    editor = mount(window, source);
                    view = editor_text_view(editor);
                } else {
                    view = GTK_TEXT_VIEW(gtk_text_view_new());
                    gtk_text_buffer_set_text(gtk_text_view_get_buffer(view), "one 😀\nsecond line\n", -1);
                    gtk_window_set_child(window, GTK_WIDGET(view));
                    gtk_window_present(window);
                }
                settle_viewport();
                auto *buffer = gtk_text_view_get_buffer(view);
                const auto select = [&](int at) {
                    GtkTextIter anchor, caret;
                    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, at + 1);
                    gtk_text_buffer_get_iter_at_offset(buffer, &caret, at);
                    gtk_text_buffer_select_range(buffer, &caret, &anchor);
                };
                select(4);
                settle_viewport();
                if (embedded) require(editor_reveal(editor, 0), "Could not reveal PRIMARY fixture head");
                else {
                    GtkTextIter head;
                    gtk_text_buffer_get_start_iter(buffer, &head);
                    gtk_text_buffer_place_cursor(buffer, &head);
                }
                g_signal_emit_by_name(view, "insert-at-cursor", "Offline ");
                if (boundary) finish_native_gesture(GTK_WIDGET(view));
                select(12);
                settle_viewport();
                if (!gtk_text_buffer_get_has_selection(buffer)) ++lost;
                if (embedded) check_text(editor, "Offline " + source);
                GtkTextIter head, tail;
                gtk_text_buffer_get_bounds(buffer, &head, &tail);
                const std::unique_ptr<char, decltype(&g_free)> displayed(
                    gtk_text_buffer_get_text(buffer, &head, &tail, TRUE), g_free);
                require(std::string_view(displayed.get()) == "Offline one 😀\nsecond line\n",
                        "PRIMARY replay changed native text");
                if (boundary) {
                    GtkTextIter caret, anchor;
                    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
                    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
                    require(gtk_text_iter_get_offset(&caret) == 12 && gtk_text_iter_get_offset(&anchor) == 13,
                            "Native event boundary lost the directed emoji selection");
                    g_signal_emit_by_name(view, "copy-clipboard");
                    require(clipboard_text(GTK_WIDGET(view)) == "😀", "Native event boundary changed Copy");
                }
                if (trial == 29 && boundary)
                    capture_text_view(window, view, directory / (embedded ? "embedded.png" : "stock.png"));
            }
            std::ofstream record(directory / (std::string(embedded ? "embedded" : "stock")
                + (boundary ? "-boundary.txt" : "-same-turn.txt")));
            require(bool(record), "Could not record PRIMARY gesture observations");
            record << "trials=30\nlostSelections=" << lost << '\n';
            if (boundary) record << "caret=12\nanchor=13\ncopy=😀\n";
            std::cout << (embedded ? "Embedded" : "Stock") << " PRIMARY "
                      << (boundary ? "with event boundary" : "same turn") << ": " << lost << "/30 lost\n";
            require(!boundary || lost == 0, "Native PRIMARY selection did not survive the event boundary");
        }
    }
}

void check_balanced_prose(GtkWindow *window, const std::filesystem::path &directory) {
    const std::string words = "aaaaa bbbbb ccc ddd eeeee ggggggg hhhh iiiii ";
    std::string source;
    for (int i = 0; i < 8; ++i) source += words;
    source += "\r\nUnicode café 🐝 e\u0301 אבג العربية 中文かな\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    struct Rows { std::vector<int> starts, widths; double cost = 0; };
    const auto rows = [&] {
        Rows result;
        GdkRectangle visible;
        gtk_text_view_get_visible_rect(view, &visible);
        const auto room = visible.width - gtk_text_view_get_left_margin(view) - gtk_text_view_get_right_margin(view);
        GtkTextIter start;
        gtk_text_buffer_get_start_iter(buffer, &start);
        while (gtk_text_iter_get_line(&start) == 0) {
            auto end = start;
            gtk_text_view_forward_display_line_end(view, &end);
            auto last = end;
            while (gtk_text_iter_compare(&last, &start) > 0) {
                auto prior = last;
                gtk_text_iter_backward_char(&prior);
                if (!g_unichar_isspace(gtk_text_iter_get_char(&prior))) break;
                last = prior;
            }
            auto glyph = last;
            if (gtk_text_iter_compare(&glyph, &start) > 0) gtk_text_iter_backward_char(&glyph);
            GdkRectangle left, right;
            gtk_text_view_get_iter_location(view, &start, &left);
            gtk_text_view_get_iter_location(view, &glyph, &right);
            result.starts.push_back(gtk_text_iter_get_offset(&start));
            result.widths.push_back(right.x + right.width - left.x);
            auto next = start;
            if (!gtk_text_view_forward_display_line(view, &next) || gtk_text_iter_equal(&next, &start) || gtk_text_iter_get_line(&next) != 0) break;
            start = next;
        }
        for (size_t i = 0; i + 1 < result.widths.size(); ++i) {
            const auto slack = double(room - result.widths[i]);
            result.cost += slack * slack;
        }
        return result;
    };
    const auto save = [&](const char *kind, int width, Rows observed) {
        const auto stem = std::string(kind) + "-" + std::to_string(width);
        capture_text_view(window, view, directory / (stem + ".png"));
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
        g_key_file_set_double(receipt.get(), "rows", "squaredSlackExcludingLast", observed.cost);
        g_key_file_set_integer_list(receipt.get(), "rows", "nativeStarts", observed.starts.data(), observed.starts.size());
        g_key_file_set_integer_list(receipt.get(), "rows", "nativeWidths", observed.widths.data(), observed.widths.size());
        require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr), "Could not retain GTK prose rows");
    };
    bool improved = false;
    for (int width : {130, 150, 170, 190, 210, 230, 250}) {
        editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
        gtk_window_set_default_size(window, width, 700);
        settle_viewport();
        const auto greedy = rows();
        save("greedy", width, greedy);
        GtkTextIter anchor, caret;
        gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 20);
        gtk_text_buffer_get_iter_at_offset(buffer, &caret, 4);
        gtk_text_buffer_select_range(buffer, &caret, &anchor);
        editor_set_prose_wrap(editor, true);
        settle_viewport();
        check_text(editor, source);
        require(gtk_text_buffer_get_line_count(buffer) == 3, "Balanced prose inserted native newlines");
        gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
        gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
        require(gtk_text_iter_get_offset(&anchor) == 20 && gtk_text_iter_get_offset(&caret) == 4,
                "Balanced prose changed the directed selection");
        const auto balanced = rows();
        save("balanced", width, balanced);
        if (balanced.cost < greedy.cost && balanced.starts != greedy.starts && balanced.starts.size() == greedy.starts.size()) {
            improved = true;
            std::cout << "GTK prose at " << width << " pixels reduced native squared slack from " << greedy.cost
                      << " to " << balanced.cost << " across " << balanced.starts.size() << " rows\n";
            break;
        }
    }
    require(improved, "GTK prose never improved actual native row raggedness over greedy wrapping");
    const auto mono_rows = rows().starts;
    gtk_text_view_set_monospace(view, FALSE);
    settle_viewport();
    require(rows().starts != mono_rows, "GTK prose kept stale rows after a native font change");
    save("proportional-font", gtk_widget_get_width(GTK_WIDGET(view)), rows());
    gtk_text_view_set_monospace(view, TRUE);
    settle_viewport();
    require(rows().starts == mono_rows, "GTK prose did not restore measured rows after restoring its native font");
    check_text(editor, source);
    GtkTextIter visual;
    gtk_text_buffer_get_start_iter(buffer, &visual);
    do {
        require(g_unichar_combining_class(gtk_text_iter_get_char(&visual)) == 0,
                "GTK prose started a visual row inside a combining grapheme");
    } while (gtk_text_view_forward_display_line(view, &visual));
    g_signal_emit_by_name(view, "select-all", TRUE);
    g_signal_emit_by_name(view, "copy-clipboard");
    require(clipboard_text(editor) == source, "Balanced prose Copy changed Unicode or CRLF source");
    GtkTextIter point;
    gtk_text_buffer_get_iter_at_offset(buffer, &point, 3);
    gtk_text_buffer_place_cursor(buffer, &point);
    g_signal_emit_by_name(view, "insert-at-cursor", "!");
    settle_viewport();
    auto changed = source; changed.insert(3, "!");
    check_text(editor, changed);
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Could not Undo a balanced prose edit");
    settle_viewport();
    check_text(editor, source);
    editor_set_prose_wrap(editor, false);
    settle_viewport();
    check_text(editor, source);
}

#ifdef HICK_EDITOR_GTK_COLLABORATION
void check_balanced_prose_replicas(GtkWindow *window) {
    auto *other = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(other, 360, 216);
    auto *first = mount_widget(window, create_collaborative_editor(301));
    auto *second = mount_widget(other, create_collaborative_editor(302));
    std::string source;
    for (int i = 0; i < 100; ++i) source += "aa bb cc dddd eeeeee ";
    source += "\r\n";
    const std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)> seed(hick_editor_replica_open(303), hick_editor_replica_close);
    const std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)> initial(hick_editor_replica_snapshot(seed.get()), hick_editor_release);
    const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> packet(
        hick_editor_replica_replace(seed.get(), initial.get(), 0, 0,
            reinterpret_cast<const uint8_t *>(source.data()), source.size()), hick_editor_blob_close);
    require(bool(packet), "Could not seed the balanced prose replicas");
    const std::span<const uint8_t> bytes(hick_editor_blob_data(packet.get()), hick_editor_blob_len(packet.get()));
    require(editor_apply_update(first, bytes) == ReplicaUpdate::Applied && editor_apply_update(second, bytes) == ReplicaUpdate::Applied,
            "Could not join the balanced prose source history");
    editor_set_prose_wrap(first, true);
    editor_set_prose_wrap(second, true);
    settle_viewport();
    GtkTextIter start, next;
    gtk_text_buffer_get_start_iter(native(first), &start); next = start;
    require(gtk_text_view_forward_display_line(editor_text_view(first), &next) && gtk_text_iter_get_line(&next) == 0,
            "The prose replica did not render a real continuation");
    const auto first_base = editor_state_vector(first).value(), second_base = editor_state_vector(second).value();
    require(editor_reveal(first, 0) && editor_reveal(second, hick_editor_utf16_length(editor_snapshot(second))),
            "Could not position the concurrent prose edits");
    g_signal_emit_by_name(editor_text_view(first), "insert-at-cursor", "O");
    g_signal_emit_by_name(editor_text_view(second), "insert-at-cursor", "N");
    std::vector<uint8_t> caret;
    require(editor_on_local_caret(second, [&](auto anchor) { caret = std::move(anchor); }) && editor_reveal(second, 20),
            "Could not observe a wrapped prose peer caret");
    settle_viewport();
    require(editor_set_peer_caret(first, 302, caret, GdkRGBA{1, 0, 1, 1}) && editor_peer_caret(first, 302) == 21,
            "The wrapped prose peer caret did not follow the concurrent prefix");
    GtkTextIter reading_point;
    gtk_text_buffer_get_iter_at_offset(native(first), &reading_point, 20);
    auto *mark = gtk_text_buffer_create_mark(native(first), nullptr, &reading_point, TRUE);
    require(mark != nullptr, "Could not place the native prose reading mark");
    GtkTextIter before;
    gtk_text_buffer_get_iter_at_mark(native(first), &before, mark);
    const auto reading = gtk_text_iter_get_offset(&before);
    require(editor_apply_update(first, editor_update_since(second, first_base).value()) == ReplicaUpdate::Applied &&
            editor_apply_update(second, editor_update_since(first, second_base).value()) == ReplicaUpdate::Applied,
            "Could not merge balanced prose edits");
    settle_viewport();
    check_text(first, "O" + source + "N"); check_text(second, "O" + source + "N");
    GtkTextIter after;
    gtk_text_buffer_get_iter_at_mark(native(first), &after, mark);
    require(gtk_text_iter_get_offset(&after) == reading, "Prose refresh discarded an unchanged native reading mark");
    gtk_text_buffer_delete_mark(native(first), mark);
    gtk_window_present(window);
    require(rendered_peer_color(window, editor_text_view(first)), "The balanced prose peer caret painted no native pixels");
    require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(first)), "text.undo", nullptr), "Balanced prose local Undo failed");
    check_text(first, source + "N");
    require(editor_apply_update(second, editor_update_since(first, editor_state_vector(second).value()).value()) == ReplicaUpdate::Applied,
            "Could not deliver actor-local prose Undo");
    check_text(second, source + "N");
    require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.undo", nullptr), "The other prose actor lost its local Undo");
    check_text(second, source);
    require(editor_apply_update(first, editor_update_since(second, editor_state_vector(first).value()).value()) == ReplicaUpdate::Applied,
            "Could not converge the second prose Undo");
    check_text(first, source);
    editor_on_local_caret(second, {});
    gtk_window_destroy(other);
    std::cout << "Two balanced GTK prose views preserved a peer caret, native mark and actor-local Undo through concurrent edits\n";
}

void check_composing_replicas(GtkWindow *window, const std::filesystem::path &directory) {
    // A valid source mutation may precede the native paint frame. Capture only
    // an actual render node, with a bounded wait rather than a fixed sleep.
    const auto capture = [](GtkWindow *host, GtkTextView *view, const std::filesystem::path &path) {
        gtk_window_present(host);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        do {
            gtk_widget_queue_draw(GTK_WIDGET(view)); settle_viewport();
            if (!capture_widget(host, GTK_WIDGET(view), path, true).empty()) return;
        } while (std::chrono::steady_clock::now() < deadline);
        throw std::runtime_error("Composing replica produced no native frame for " + path.string());
    };
    for (bool commit : {false, true}) {
        auto *other = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(other, 560, 216);
        auto *first = mount_widget(window, create_collaborative_editor(401));
        auto *second = mount_widget(other, create_collaborative_editor(402));
        const std::string source = "aa café 🐝\r\nsecond row\r\n";
        const std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)> seed(hick_editor_replica_open(403), hick_editor_replica_close);
        const std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)> base(hick_editor_replica_snapshot(seed.get()), hick_editor_release);
        const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> packet(hick_editor_replica_replace(seed.get(), base.get(), 0, 0,
            reinterpret_cast<const uint8_t *>(source.data()), source.size()), hick_editor_blob_close);
        require(bool(packet), "Could not seed composing replicas");
        const std::span<const uint8_t> bytes(hick_editor_blob_data(packet.get()), hick_editor_blob_len(packet.get()));
        require(editor_apply_update(first, bytes) == ReplicaUpdate::Applied && editor_apply_update(second, bytes) == ReplicaUpdate::Applied,
                "Could not join composing replicas");
        auto *view = editor_text_view(first); GtkIMContext *context = nullptr;
        const std::unique_ptr<GListModel, decltype(&g_object_unref)> controllers(gtk_widget_observe_controllers(GTK_WIDGET(view)), g_object_unref);
        for (guint n = 0; n < g_list_model_get_n_items(controllers.get()); ++n) {
            const std::unique_ptr<GObject, decltype(&g_object_unref)> item(G_OBJECT(g_list_model_get_item(controllers.get(), n)), g_object_unref);
            if (GTK_IS_EVENT_CONTROLLER_KEY(item.get())) context = gtk_event_controller_key_get_im_context(GTK_EVENT_CONTROLLER_KEY(item.get()));
            if (context) break;
        }
        require(context, "Composing replica has no native IM context");
        settle_viewport();
        GtkTextIter start; GtkTextIter end;
        gtk_text_buffer_get_iter_at_offset(native(first), &start, 0); gtk_text_buffer_get_iter_at_offset(native(first), &end, 2);
        gtk_text_buffer_select_range(native(first), &end, &start); finish_native_gesture(GTK_WIDGET(view));
        const auto selected = editor_source_selection(first);
        require(selected && selected->anchor == 0 && selected->caret == 2, "Could not select composing replica source");
        g_signal_emit_by_name(context, "preedit-start");
        gtk_text_buffer_delete_selection(native(first), TRUE, TRUE);
        const auto vector = editor_state_vector(first).value();
        std::vector<uint8_t> peer_caret;
        require(editor_on_local_caret(second, [&](auto position) { peer_caret = std::move(position); }), "Could not observe composing peer caret");
        require(editor_reveal(second, hick_editor_utf16_length(editor_snapshot(second))), "Could not place peer suffix");
        g_signal_emit_by_name(editor_text_view(second), "insert-at-cursor", "REMOTE");
        settle_viewport();
        const auto deferred = editor_update_since(second, vector).value();
        require(editor_apply_update(first, deferred) == ReplicaUpdate::Busy, "Peer packet changed a composing native draft");
        check_text(first, source); check_text(second, source + "REMOTE");
        const auto stem = std::string(commit ? "commit" : "cancel");
        std::ofstream receipt(directory / (stem + ".csv")); receipt << "phase,firstUnits,secondUnits\n";
        const auto record = [&](const char *phase) { receipt << phase << ',' << hick_editor_utf16_length(editor_snapshot(first)) << ','
            << hick_editor_utf16_length(editor_snapshot(second)) << std::endl; };
        record("deferred"); capture(window, view, directory / (stem + "-draft.png"));
        if (commit) g_signal_emit_by_name(context, "commit", "候補🐝"); else g_signal_emit_by_name(context, "preedit-end");
        settle_viewport();
        const auto local = commit ? std::string("候補🐝") + source.substr(2) : source;
        check_text(first, local);
        require(editor_apply_update(first, deferred) == ReplicaUpdate::Applied, "Retained peer packet failed after composition");
        require(editor_apply_update(first, deferred) == ReplicaUpdate::Unchanged, "Retried peer packet was not idempotent");
        require(editor_apply_update(second, editor_update_since(first, editor_state_vector(second).value()).value()) == (commit ? ReplicaUpdate::Applied : ReplicaUpdate::Unchanged),
                "Could not publish composition to peer");
        settle_viewport(); check_text(first, local + "REMOTE"); check_text(second, local + "REMOTE"); record("converged");
        require(!peer_caret.empty() && editor_set_peer_caret(first, 402, peer_caret, GdkRGBA{1, 0, 1, 1})
            && editor_peer_caret(first, 402) == hick_editor_utf16_length(editor_snapshot(first)),
            "Peer caret failed to resolve after deferred composition merge");
        capture(window, view, directory / (stem + "-converged.png"));
        gtk_window_present(other); settle_viewport();
        capture(other, editor_text_view(second), directory / (stem + "-peer.png"));
        gtk_window_present(window); settle_viewport();
        if (commit) {
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Composition local Undo unavailable");
            settle_viewport(); check_text(first, source + "REMOTE");
            const auto restored = editor_source_selection(first);
            require(restored && restored->anchor == 0 && restored->caret == 2,
                    "Composition actor Undo lost its original source selection");
            require(editor_peer_caret(first, 402) == hick_editor_utf16_length(editor_snapshot(first)),
                    "Composition actor Undo displaced the peer suffix caret");
            require(editor_apply_update(second, editor_update_since(first, editor_state_vector(second).value()).value()) == ReplicaUpdate::Applied,
                    "Could not deliver composition actor Undo");
            check_text(second, source + "REMOTE"); record("local-undo");
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr), "Composition local Redo unavailable");
            settle_viewport(); check_text(first, local + "REMOTE");
            require(editor_apply_update(second, editor_update_since(first, editor_state_vector(second).value()).value()) == ReplicaUpdate::Applied,
                    "Could not deliver composition actor Redo");
            check_text(second, local + "REMOTE"); record("local-redo");
            require(editor_peer_caret(first, 402) == hick_editor_utf16_length(editor_snapshot(first)),
                    "Composition actor Redo displaced the peer suffix caret");
            capture(window, view, directory / "commit-local-redo.png");
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Composition repeated Undo unavailable");
            settle_viewport(); check_text(first, source + "REMOTE");
            require(editor_apply_update(second, editor_update_since(first, editor_state_vector(second).value()).value()) == ReplicaUpdate::Applied,
                    "Could not deliver repeated composition actor Undo");
            check_text(second, source + "REMOTE");
        }
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.undo", nullptr), "Peer suffix Undo unavailable");
        settle_viewport(); check_text(second, source);
        require(editor_apply_update(first, editor_update_since(second, editor_state_vector(first).value()).value()) == ReplicaUpdate::Applied,
                "Could not deliver suffix actor Undo");
        check_text(first, source); record("peer-undo");
        require(editor_peer_caret(first, 402) == hick_editor_utf16_length(editor_snapshot(first)),
                "Peer caret failed to follow suffix actor Undo");
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.redo", nullptr), "Peer suffix Redo unavailable");
        settle_viewport(); check_text(second, source + "REMOTE");
        require(editor_apply_update(first, editor_update_since(second, editor_state_vector(first).value()).value()) == ReplicaUpdate::Applied,
                "Could not deliver suffix actor Redo");
        check_text(first, source + "REMOTE"); record("peer-redo");
        require(editor_peer_caret(first, 402) == hick_editor_utf16_length(editor_snapshot(first)),
                "Peer caret failed to follow suffix actor Redo");
        capture(window, view, directory / (stem + "-peer-redo.png"));
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.undo", nullptr), "Peer repeated Undo unavailable");
        settle_viewport(); check_text(second, source);
        require(editor_apply_update(first, editor_update_since(second, editor_state_vector(first).value()).value()) == ReplicaUpdate::Applied,
                "Could not deliver repeated suffix actor Undo");
        check_text(first, source); record("restored");
        editor_on_local_caret(second, {});
        gtk_window_destroy(other);
    }
    std::cout << "Verified two GTK replicas defer and retry peer packets through IM commit/cancel and actor-local Undo/Redo\n";
}

#ifdef HICK_EDITOR_GTK_ROOMS
void check_whole_composing_room(const char *endpoint, const std::filesystem::path &directory,
                                const std::filesystem::path &document) {
#ifdef GDK_WINDOWING_X11
    std::string source;
    for (int n = 0; n < 1200; ++n) source += "row café 🐝 e\u0301 0123456789\r\n";
    const auto persisted = [&](const std::string &expected) {
        const auto deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
        do {
            std::ifstream file(document, std::ios::binary);
            if (std::string(std::istreambuf_iterator<char>(file), {}) == expected) return;
            while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(2000);
        } while (g_get_monotonic_time() < deadline);
        throw std::runtime_error("Live composition room did not persist expected source");
    };
    for (bool commit : {false, true}) {
        const uint32_t actor = commit ? 421 : 411;
        auto *window = GTK_WINDOW(gtk_window_new()); auto *other = GTK_WINDOW(gtk_window_new());
        gtk_window_set_default_size(window, 560, 216); gtk_window_set_default_size(other, 560, 216);
        auto *first = mount_widget(window, create_collaborative_editor(actor));
        auto *second = mount_widget(other, create_collaborative_editor(actor + 1));
        require(editor_join_room(first, endpoint) && editor_join_room(second, endpoint), "Could not join whole-composition room");
        await_room(first, second); await_text(first, source); await_text(second, source);
        auto *view = editor_text_view(first); GtkIMContext *context = nullptr;
        const std::unique_ptr<GListModel, decltype(&g_object_unref)> controllers(gtk_widget_observe_controllers(GTK_WIDGET(view)), g_object_unref);
        for (guint n = 0; n < g_list_model_get_n_items(controllers.get()); ++n) {
            const std::unique_ptr<GObject, decltype(&g_object_unref)> item(G_OBJECT(g_list_model_get_item(controllers.get(), n)), g_object_unref);
            if (GTK_IS_EVENT_CONTROLLER_KEY(item.get())) context = gtk_event_controller_key_get_im_context(GTK_EVENT_CONTROLLER_KEY(item.get()));
            if (context) break;
        }
        require(context, "Whole-composition room has no native IM context");
        const auto xid = std::to_string(gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window))));
        dispatch_pointer({"windowfocus", "--sync", xid, "key", "ctrl+End", "key", "ctrl+a", "sleep", "0.15"});
        const auto selected = editor_source_selection(first);
        require(selected && selected->anchor == 32400 && selected->caret == 0 && editor_source_offset(first, 0).value_or(0) > 0,
                "Room replay did not select whole source through a virtualized tail");
        await_peer_selection(second, actor, *selected);
        g_signal_emit_by_name(context, "preedit-start"); gtk_text_buffer_delete_selection(native(first), TRUE, TRUE);
        require(editor_reveal(second, hick_editor_utf16_length(editor_snapshot(second))), "Could not reveal live peer suffix");
        g_signal_emit_by_name(editor_text_view(second), "insert-at-cursor", "REMOTE");
        await_text(second, source + "REMOTE"); persisted(source + "REMOTE");
        // The server has accepted the peer mutation. Give the room multiple
        // 25ms drain turns while the native draft remains authoritative.
        for (int turn = 0; turn < 5; ++turn) {
            settle_viewport(); check_text(first, source);
            const auto range = editor_source_selection(first);
            require(range && range->anchor == 32400 && range->caret == 0, "Live peer traffic changed private whole-source selection");
        }
        const auto stem = std::string(commit ? "commit" : "cancel");
        std::ofstream receipt(directory / (stem + ".csv")); receipt << "phase,firstUnits,secondUnits,anchor,caret\n";
        const auto record = [&](const char *phase) {
            const auto range = editor_source_selection(first); require(bool(range), "Live room selection stayed busy");
            receipt << phase << ',' << hick_editor_utf16_length(editor_snapshot(first)) << ',' << hick_editor_utf16_length(editor_snapshot(second))
                << ',' << range->anchor << ',' << range->caret << std::endl;
        };
        record("deferred");
        if (commit) g_signal_emit_by_name(context, "commit", "候補🐝"); else g_signal_emit_by_name(context, "preedit-end");
        const auto merged = commit ? std::string("候補🐝REMOTE") : source + "REMOTE";
        await_text(first, merged); await_text(second, merged); persisted(merged); record("converged");
        const auto range = editor_source_selection(first); require(bool(range), "Converged whole selection unavailable");
        for (int turn = 0; turn < 5; ++turn) {
            settle_viewport(); record("presence-wait");
            const auto stable = editor_source_selection(first);
            require(stable && stable->anchor == range->anchor && stable->caret == range->caret,
                    "Native refresh asynchronously changed the converged source selection");
        }
        await_peer_selection(second, actor, *range);
        gtk_window_present(window); settle_viewport();
        const auto paint_deadline = g_get_monotonic_time() + 2 * G_TIME_SPAN_SECOND;
        while (capture_widget(window, GTK_WIDGET(view), directory / (stem + "-merged.png"), true).empty()) {
            require(g_get_monotonic_time() < paint_deadline, "Live composition produced no native render node");
            gtk_widget_queue_draw(GTK_WIDGET(view)); settle_viewport();
        }
        if (commit) {
            require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Whole-composition actor Undo unavailable");
            await_text(first, source + "REMOTE"); await_text(second, source + "REMOTE"); persisted(source + "REMOTE"); record("local-undo");
            const auto restored = editor_source_selection(first); require(bool(restored), "Whole-composition Undo selection unavailable");
            await_peer_selection(second, actor, *restored);
        }
        require(gtk_widget_activate_action(GTK_WIDGET(editor_text_view(second)), "text.undo", nullptr), "Live suffix actor Undo unavailable");
        await_text(first, source); await_text(second, source); persisted(source); record("peer-undo");
        gtk_window_destroy(other); gtk_window_destroy(window);
    }
    std::cout << "Verified live GTK room defers whole-source composition, converges and persists both actor Undo operations\n";
#else
    throw std::runtime_error("Whole-composition room replay requires X11");
#endif
}
#endif

#endif

void check_prose_paragraphs(GtkWindow *window, const std::filesystem::path &directory) {
    const std::string source = "One café 🐝 e\u0301\r\nsecond words\nthird words.\r\n\r\n```text\r\ncode\r\n```\r\n";
    const std::string folded = "One café 🐝 e\u0301 second words third words.\n\n```text\ncode\n```\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    editor_set_prose_wrap(editor, true);
    settle_viewport();
    const auto native_text = [&] {
        GtkTextIter first, last;
        gtk_text_buffer_get_bounds(buffer, &first, &last);
        const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_iter_get_text(&first, &last), g_free);
        return std::string(text.get());
    };
    const auto literal = native_text();
    const auto source_lines = gtk_text_buffer_get_line_count(buffer);
    const auto endings = [&](SharedSource base) {
        HickEditorRange first{}, second{};
        require(hick_editor_line_utf16(base.get(), 0, &first) == HICK_EDITOR_OK &&
                hick_editor_line_utf16(base.get(), 1, &second) == HICK_EDITOR_OK, "Could not read paragraph ending bounds");
        return std::vector<size_t>{first.end - 2, second.end - 1};
    };
    const auto finish = [&](auto &future) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (future.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
            require(std::chrono::steady_clock::now() < deadline, "Paragraph preparation did not finish");
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        return future.get();
    };
    auto captured = editor_capture_source(editor);
    require(bool(captured), "Could not retain a source for paragraph preparation");
    const auto starts = endings(captured);
    const auto first_break_byte = source.find("\r\n");
    const auto split_emoji = size_t(g_utf8_strlen(source.data(), source.find("🐝"))) + 1;
    require(!prepare_prose_endings(captured, {starts[0], starts[0]}) &&
            !prepare_prose_endings(captured, {starts[1], starts[0]}) &&
            !prepare_prose_endings(captured, {starts[0] + 1}) &&
            !prepare_prose_endings(captured, {split_emoji}) && !prepare_prose_endings(captured, {0}),
            "Paragraph preparation admitted duplicate, unsorted, partial-CRLF, surrogate or non-ending offsets");
    std::promise<void> gate;
    auto held = gate.get_future().share();
    auto pending = std::async(std::launch::async, [captured, starts, held] {
        held.wait();
        return prepare_prose_endings(captured, starts);
    });
    g_signal_emit_by_name(view, "insert-at-cursor", "O");
    check_text(editor, "O" + source);
    gate.set_value();
    auto old = finish(pending);
    require(bool(old) && !editor_set_prose_endings(editor, old), "A delayed old paragraph classification was admitted");
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Could not Undo the edit made during preparation");
    settle_viewport();
    check_text(editor, source);
    require(!editor_set_prose_endings(editor, old), "Undo revived old paragraph classification by equal bytes");
    const auto prepare_current = [&] {
        const auto current = editor_capture_source(editor);
        auto future = std::async(std::launch::async, [current, &endings] { return prepare_prose_endings(current, endings(current)); });
        return finish(future);
    };
    auto current = prepare_current();
    require(bool(current) && editor_set_prose_endings(editor, current), "Could not attach current paragraph classification");
    settle_viewport();
    require(native_text() == folded && gtk_text_buffer_get_line_count(buffer) == source_lines - 2,
            "GTK did not fold only the classified source endings");
    check_text(editor, source);
    require(!editor_set_prose_endings(editor, {}) && native_text() == folded,
            "A failed preparation changed the current paragraph view");
    capture_text_view(window, view, directory / "folded.png");
    const auto folded_space = int(g_utf8_strlen(source.data(), first_break_byte));
    GtkTextIter first, last;
    gtk_text_buffer_get_iter_at_offset(buffer, &first, folded_space);
    last = first; gtk_text_iter_forward_char(&last);
    gtk_text_buffer_select_range(buffer, &last, &first);
    const auto selected_ending = editor_source_selection(editor).value();
    require(selected_ending.anchor == starts[0] && selected_ending.caret == starts[0] + 2 &&
            editor_source_offset(editor, folded_space) == starts[0] && editor_source_offset(editor, folded_space + 1) == starts[0] + 2,
            "Native paragraph selection did not map to the whole source CRLF");
    g_signal_emit_by_name(view, "copy-clipboard");
    require(clipboard_text(editor) == "\r\n", "Copy of one folded native space did not return the whole source CRLF");
    gtk_text_buffer_place_cursor(buffer, &last);
    g_signal_emit_by_name(view, "insert-at-cursor", "X");
    auto inserted = source; inserted.insert(first_break_byte + 2, "X");
    check_text(editor, inserted);
    settle_viewport();
    require(gtk_text_buffer_get_line_count(buffer) == source_lines && native_text().find("\nXsecond") != std::string::npos,
            "An edit kept stale soft-ending presentation");
    require(!editor_set_prose_endings(editor, current), "An old paragraph model survived an edit");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    settle_viewport(); check_text(editor, source);
    require(!editor_set_prose_endings(editor, current), "Undo re-admitted retired paragraph metadata");
    current = prepare_current();
    require(editor_set_prose_endings(editor, current), "Could not reclassify restored paragraph source");
    settle_viewport();
    gtk_text_buffer_get_iter_at_offset(buffer, &first, folded_space);
    last = first; gtk_text_iter_forward_char(&last);
    gtk_text_buffer_select_range(buffer, &last, &first);
    g_signal_emit_by_name(view, "backspace");
    auto joined = source; joined.erase(first_break_byte, 2);
    check_text(editor, joined);
    settle_viewport();
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    settle_viewport(); check_text(editor, source);
    current = prepare_current();
    require(editor_set_prose_endings(editor, current), "Could not reapply paragraph classification after native deletion Undo");
    settle_viewport();
    const auto unchanged = editor_capture_source(editor);
    editor_set_prose_wrap(editor, false);
    settle_viewport(); require(native_text() == literal, "Turning prose off did not restore literal source endings");
    editor_set_prose_wrap(editor, true);
    settle_viewport(); require(native_text() == folded, "Turning prose on lost current paragraph classification");
    require(hick_editor_snapshot_matches(unchanged.get(), editor_snapshot(editor)), "A projection toggle changed source revision or history");
    g_signal_emit_by_name(view, "preedit-changed", "候補");
    require(!editor_set_prose_endings(editor, current), "Paragraph layout changed during native preedit");
    settle_viewport(); require(native_text() == folded, "Preedit changed the folded paragraph");
    g_signal_emit_by_name(view, "preedit-changed", "");
    settle_viewport();
    gtk_text_buffer_begin_user_action(buffer);
    require(!editor_capture_source(editor) && !editor_set_prose_endings(editor, current)
            && !editor_source_selection(editor) && !editor_source_offset(editor, 0),
            "Paragraph admission or mapping exposed an active native edit");
    gtk_text_buffer_end_user_action(buffer);
    settle_viewport();
    gtk_text_view_set_editable(view, FALSE);
    require(editor_set_prose_endings(editor, prepare_prose_endings(unchanged, {})), "Read-only source could not clear presentation with current metadata");
    settle_viewport(); require(native_text() == literal, "An empty classification did not clear folding");
    require(editor_set_prose_endings(editor, current), "Read-only source could not attach paragraph presentation");
    settle_viewport(); require(native_text() == folded, "Read-only paragraph presentation did not arrive");
    check_text(editor, source);
    capture_text_view(window, view, directory / "readonly-folded.png");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    g_key_file_set_string(receipt.get(), "paragraph", "source", source.c_str());
    g_key_file_set_string(receipt.get(), "paragraph", "nativeText", native_text().c_str());
    g_key_file_set_int64(receipt.get(), "paragraph", "sourceUtf16", hick_editor_utf16_length(editor_snapshot(editor)));
    g_key_file_set_integer(receipt.get(), "paragraph", "literalNativeLines", source_lines);
    g_key_file_set_integer(receipt.get(), "paragraph", "foldedNativeLines", gtk_text_buffer_get_line_count(buffer));
    require(g_key_file_save_to_file(receipt.get(), (directory / "paragraph.ini").c_str(), nullptr), "Could not retain paragraph source/native evidence");
    require(!editor_source_offset(editor, -1) && !editor_source_offset(editor, gtk_text_buffer_get_char_count(buffer) + 1),
            "Paragraph mapping accepted an out-of-window native offset");
    auto owned_after_close = editor_capture_source(editor);
    auto *other = mount(window, source);
    auto late = prepare_prose_endings(owned_after_close, starts);
    require(bool(late) && !editor_set_prose_endings(other, late), "A classification crossed document identity after its original view closed");
    editor = mount(window, "x\ry");
    view = editor_text_view(editor);
    buffer = native(editor);
    auto lone_source = editor_capture_source(editor);
    auto lone = prepare_prose_endings(lone_source, {1});
    require(bool(lone), "Paragraph preparation refused a whole lone CR ending");
    editor_set_prose_wrap(editor, true);
    require(editor_set_prose_endings(editor, lone), "Could not attach a soft lone CR");
    settle_viewport();
    require(native_text() == "x y", "A soft lone CR did not become one mapped native space");
    check_text(editor, "x\ry");
    std::cout << "GTK folded mixed source endings into a native paragraph, kept exact CRLF editing/Copy/Undo, and refused stale or busy metadata\n";
}

void check_paragraph_reading(GtkWindow *window, const std::filesystem::path &directory, bool collaborative = false) {
    std::string source;
    for (int row = 0; row < 128; ++row)
        source += "row " + std::to_string(row) + " café 🐝 aa bb cc dddd eeeeee together as one paragraph\r\n";
    GtkWidget *editor = nullptr;
#ifdef HICK_EDITOR_GTK_COLLABORATION
    GtkWindow *peer_window = nullptr;
    GtkWidget *peer = nullptr;
    if (collaborative) {
        peer_window = GTK_WINDOW(gtk_window_new());
        gtk_window_set_default_size(peer_window, 300, 216);
        editor = mount_widget(window, create_collaborative_editor(401));
        peer = mount_widget(peer_window, create_collaborative_editor(402));
        const std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)> seed(hick_editor_replica_open(403), hick_editor_replica_close);
        const std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)> empty(hick_editor_replica_snapshot(seed.get()), hick_editor_release);
        const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> packet(
            hick_editor_replica_replace(seed.get(), empty.get(), 0, 0, reinterpret_cast<const uint8_t *>(source.data()), source.size()), hick_editor_blob_close);
        require(bool(packet), "Could not seed the collaborative source paragraph");
        const std::span<const uint8_t> bytes(hick_editor_blob_data(packet.get()), hick_editor_blob_len(packet.get()));
        require(editor_apply_update(editor, bytes) == ReplicaUpdate::Applied && editor_apply_update(peer, bytes) == ReplicaUpdate::Applied,
                "Could not mount two paragraph peers from shared history");
        require(editor_reveal(editor, 0), "Could not position the paragraph peer at its source head");
    } else
#endif
        editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    editor_set_prose_wrap(editor, true);
    settle_viewport();
    auto captured = editor_capture_source(editor);
    std::vector<size_t> endings;
    for (size_t row = 0; row < 127; ++row) {
        HickEditorRange line{};
        require(hick_editor_line_utf16(captured.get(), row, &line) == HICK_EDITOR_OK, "Could not classify the long paragraph");
        endings.push_back(line.end - 2);
    }
    auto future = std::async(std::launch::async, [captured, endings] { return prepare_prose_endings(captured, endings); });
    const auto prepared_by = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (future.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
        require(std::chrono::steady_clock::now() < prepared_by, "Long paragraph preparation did not finish");
        if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
    }
    auto metadata = future.get();
    require(bool(metadata), "Could not prepare the long source paragraph");
    GtkTextIter caret, anchor, seek;
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 3);
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 10);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    gtk_text_buffer_get_iter_at_line(buffer, &seek, 64);
    GdkRectangle glyph;
    gtk_text_view_get_iter_location(view, &seek, &glyph);
    gtk_adjustment_set_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view)), glyph.y + 3);
    settle_viewport();
    const auto selected = editor_source_selection(editor).value();
    struct Spot { size_t first, end; int inset; };
    const auto spot = [&] {
        GdkRectangle visible, glyph;
        GtkTextIter first;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &first, 0, visible.y);
        if (!gtk_text_view_starts_display_line(view, &first)) gtk_text_view_backward_display_line_start(view, &first);
        gtk_text_view_get_iter_location(view, &first, &glyph);
        auto next = first; gtk_text_view_forward_display_line(view, &next);
        return Spot{editor_source_offset(editor, gtk_text_iter_get_offset(&first)).value(),
                    editor_source_offset(editor, gtk_text_iter_get_offset(&next)).value(), visible.y - glyph.y};
    };
    const auto check = [&](Spot before) {
        const auto after = spot();
        if (!(before.first >= after.first && before.first < after.end && before.inset == after.inset))
            std::cerr << "Paragraph source " << before.first << " inset " << before.inset << " moved to [" << after.first << ", " << after.end << ") inset " << after.inset << "\n";
        require(before.first >= after.first && before.first < after.end && before.inset == after.inset,
                "Paragraph projection/reflow moved the reading source or pixel inset");
        const auto after_selection = editor_source_selection(editor).value();
        require(after_selection.anchor == selected.anchor && after_selection.caret == selected.caret,
                "Paragraph projection/reflow lost the offscreen directed source selection");
        check_text(editor, source);
    };
    const auto before = spot();
    require(before.first > 3000 && before.inset == 3, "The paragraph fixture did not reach a deep display row");
    require(editor_set_prose_endings(editor, metadata), "Could not attach the long paragraph from its middle");
    settle_viewport();
    check(before);
    require(gtk_text_buffer_get_line_count(buffer) == 2 && gtk_text_buffer_get_char_count(buffer) < 24576,
            "The bounded paragraph did not retain its full context when folding from the middle");
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (peer) {
        const auto before_remote = spot();
        const auto vector = editor_state_vector(editor).value();
        require(editor_reveal(peer, hick_editor_utf16_length(editor_snapshot(peer))), "Could not position a remote paragraph edit");
        g_signal_emit_by_name(editor_text_view(peer), "insert-at-cursor", "N");
        settle_viewport();
        require(editor_apply_update(editor, editor_update_since(peer, vector).value()) == ReplicaUpdate::Applied,
                "Could not deliver the remote paragraph edit");
        source += "N";
        settle_viewport();
        check(before_remote);
        require(!editor_set_prose_endings(editor, metadata) && gtk_text_buffer_get_line_count(buffer) > 2,
                "A remote edit retained stale paragraph classification");
        captured = editor_capture_source(editor);
        auto refresh = std::async(std::launch::async, [captured, endings] { return prepare_prose_endings(captured, endings); });
        while (refresh.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        metadata = refresh.get();
        const auto before_refresh = spot();
        require(editor_set_prose_endings(editor, metadata), "Could not attach new paragraph classification after a remote edit");
        settle_viewport(); check(before_refresh);
    }
#endif
    capture_text_view(window, view, directory / "middle-folded.png");
    const auto prior_width = gtk_widget_get_width(GTK_WIDGET(view));
    const auto before_resize = spot();
    gtk_window_set_default_size(window, 220, 216);
    settle_viewport();
    require(gtk_widget_get_width(GTK_WIDGET(view)) < prior_width, "The paragraph fixture did not resize");
    check(before_resize);
    capture_text_view(window, view, directory / "middle-resized.png");
    const auto before_clear = spot();
    require(editor_set_prose_endings(editor, prepare_prose_endings(captured, {})), "Could not clear current paragraph presentation");
    settle_viewport(); check(before_clear);
    size_t first_source_row = 0;
    require(hick_editor_line_at(captured.get(), editor_source_offset(editor, 0).value(), &first_source_row) == HICK_EDITOR_OK &&
            gtk_text_buffer_get_line_count(buffer) == int(hick_editor_line_count(captured.get()) - first_source_row),
            "Clearing paragraph presentation did not restore the bounded source endings");
    require(editor_set_prose_endings(editor, metadata), "Could not stage paragraph reattachment before navigation");
    const auto folded_by = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (gtk_text_buffer_get_line_count(buffer) != 2) {
        require(std::chrono::steady_clock::now() < folded_by, "Paragraph reattachment did not run");
        if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
    }
    require(editor_reveal(editor, 0), "Could not navigate while paragraph scroll validation was pending");
    settle_viewport();
    require(editor_source_selection(editor)->caret == 0 && spot().first == 0,
            "A deferred paragraph scroll correction overrode newer source navigation");
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (peer_window) gtk_window_destroy(peer_window);
#endif
    std::cout << "GTK folded a 128-line paragraph from its middle and retained source reading position, pixel inset and offscreen selection across resize/clear\n";
}

#ifdef HICK_EDITOR_GTK_MARKDOWN
void check_rich_prose(GtkWindow *window, const std::filesystem::path &directory,
                      const char *node = nullptr, const char *helper = nullptr) {
    const std::string original = "😀 Lead **bold** `code` [link](https://example.test)\r\n"
        "continues with $x^2$ and more prose words.\r\n\r\n"
        "| Item | Value |\r\n| --- | --- |\r\n| **sample** | 😀 |\r\n\r\n"
        "Tail $t^2$ beside code.\r\nsoft tail words.\r\n";
    auto source = original;
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *buffer = native(editor);
    editor_set_prose_wrap(editor, true);
    const auto attach = [&] {
        auto retained = editor_capture_source(editor);
        require(bool(retained), "Could not capture rich paragraph source");
        const std::vector<size_t> starts{authored_offset(source, "continues") - 2,
                                        authored_offset(source, "soft tail") - 2};
        auto prepared = std::async(std::launch::async, [retained, starts] {
            return prepare_prose_endings(retained, starts);
        });
        const auto limit = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        while (prepared.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
            require(g_get_monotonic_time() < limit, "Rich paragraph preparation did not finish");
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        require(editor_set_prose_endings(editor, prepared.get()), "Current rich paragraph metadata was refused");
        settle_viewport();
        require(gtk_text_buffer_get_line_count(buffer) == 8, "Rich paragraph folding changed structural table rows");
        check_text(editor, source);
    };
    const auto native_at = [&](size_t offset) {
        for (int at = 0; at <= gtk_text_buffer_get_char_count(buffer); ++at)
            if (editor_source_offset(editor, at) == std::optional{offset}) return at;
        throw std::runtime_error("Rich source position was not represented by a native boundary");
    };
    const auto select = [&](size_t anchor, size_t caret) {
        GtkTextIter a, c;
        gtk_text_buffer_get_iter_at_offset(buffer, &a, native_at(anchor));
        gtk_text_buffer_get_iter_at_offset(buffer, &c, native_at(caret));
        gtk_text_buffer_select_range(buffer, &c, &a);
        const auto mapped = editor_source_selection(editor);
        require(mapped && mapped->anchor == anchor && mapped->caret == caret, "Rich selection lost source coordinates");
    };
    const auto editable_table = [&] {
        require(editor_reveal(editor, authored_offset(source, "Item")), "Could not reveal projected table");
        expect_table(editor, "Item");
        const auto limit = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        while (g_get_monotonic_time() < limit) {
            auto *grid = visible_table_grid(view);
            if (grid && GTK_IS_ENTRY(gtk_grid_get_child_at(grid, 1, 1))) return grid;
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        throw std::runtime_error("Projected table never acquired exact editable source ranges");
    };
    attach();
    const auto code = authored_offset(source, "`code`");
    select(code + 6, code);
    g_signal_emit_by_name(view, "copy-clipboard");
    require(clipboard_text(editor) == "`code`", "Projected inline syntax Copy changed source");
    std::string formula;
    bool inlined = false;
    require(editor_set_equation_renderer(editor, [&](std::string_view tex, bool inline_math) {
        formula = tex; inlined = inline_math;
        return gtk_label_new(formula.c_str());
    }) && editor_enable_table_preview(editor, true), "Could not enable rich projected capabilities");
    require(editor_reveal(editor, authored_offset(source, "x^2")), "Could not reveal folded-continuation equation");
    expect_equation(editor);
    require(formula == "x^2" && inlined, "Continuation equation used projected rather than source coordinates");
    settle_viewport();
    capture_widget(window, GTK_WIDGET(table_preview(view)), directory / "equation.png");
    auto *grid = editable_table();
    settle_viewport();
    capture_widget(window, GTK_WIDGET(table_preview(view)), directory / "table.png");
    auto *stale = GTK_EDITABLE(g_object_ref(gtk_grid_get_child_at(grid, 0, 0)));
    require(editor_reveal(editor, authored_offset(source, "Lead")), "Could not reveal adjacent prose");
    g_signal_emit_by_name(view, "insert-at-cursor", "X");
    source.insert(source.find("Lead"), "X");
    require(!table_preview(view), "Adjacent prose edit retained a stale rich preview");
    gtk_editable_set_text(stale, "Stale");
    g_signal_emit_by_name(stale, "activate");
    g_object_unref(stale);
    check_text(editor, source);
    attach();
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Adjacent prose Undo was unavailable");
    source = original;
    check_text(editor, source);
    attach();
    grid = editable_table();
    auto *entry = GTK_EDITABLE(gtk_grid_get_child_at(grid, 1, 1));
    gtk_editable_set_text(entry, "π 42");
    g_signal_emit_by_name(entry, "activate");
    source.replace(source.find("| 😀 |") + 2, std::string_view("😀").size(), "π 42");
    check_text(editor, source);
    attach();
    require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Projected table Undo was unavailable");
    source = original;
    check_text(editor, source);
    attach();
    require(editor_reveal(editor, authored_offset(source, "x^2")), "Could not revisit projected equation");
    expect_equation(editor);
    g_signal_emit_by_name(view, "insert-at-cursor", "q");
    source.insert(source.find("x^2"), "q");
    require(!table_preview(view), "Equation preview survived an adjacent source edit");
    check_text(editor, source);
    attach();
    expect_equation(editor);
    require(formula == "qx^2" && inlined, "Equation renderer retained stale source after paragraph reflow");
    const auto at = authored_offset(source, "qx^2");
    select(at + 4, at);
    gtk_window_set_default_size(window, 220, 280);
    settle_viewport();
    const auto mapped = editor_source_selection(editor);
    require(mapped && mapped->anchor == at + 4 && mapped->caret == at, "Rich reflow moved the source selection");
    g_signal_emit_by_name(view, "copy-clipboard");
    require(clipboard_text(editor) == "qx^2", "Rich reflow Copy changed selected formula source");
    capture_text_view(window, view, directory / "source-resized.png");
    if (node && helper) {
        require(editor_set_equation_renderer(editor, mathjax_renderer(node, helper)), "Could not attach real projected MathJax renderer");
        require(editor_reveal(editor, authored_offset(source, "qx^2")), "Could not reveal projected MathJax source");
        expect_equation(editor);
        auto *contents = gtk_popover_get_child(table_preview(view));
        auto *old_picture = GTK_PICTURE(g_object_ref(gtk_widget_get_first_child(contents)));
        require(!gtk_picture_get_paintable(old_picture), "Async MathJax unexpectedly completed before dispatch");
        g_signal_emit_by_name(view, "insert-at-cursor", "z");
        source.insert(source.find("qx^2"), "z");
        require(!table_preview(view), "Pending MathJax preview blocked or survived adjacent input");
        check_text(editor, source);
        attach();
        expect_equation(editor);
        contents = gtk_popover_get_child(table_preview(view));
        auto *picture = GTK_PICTURE(gtk_widget_get_first_child(contents));
        require(std::string_view(gtk_picture_get_alternative_text(picture)) == "zqx^2",
                "Current MathJax request used stale source after input");
        const auto limit = g_get_monotonic_time() + 6 * G_TIME_SPAN_SECOND;
        while (!gtk_picture_get_paintable(picture) && g_get_monotonic_time() < limit) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(2000);
        }
        require(GDK_IS_TEXTURE(gtk_picture_get_paintable(picture)), "Projected MathJax did not publish a texture");
        auto *texture = GDK_TEXTURE(gtk_picture_get_paintable(picture));
        require(gdk_texture_get_width(texture) > 10 && gdk_texture_get_height(texture) > 10 &&
                gdk_texture_get_width(texture) <= 640 && gdk_texture_get_height(texture) <= 240,
                "Projected MathJax produced invalid texture bounds");
        require(gdk_texture_save_to_png(texture, (directory / "mathjax-texture.png").c_str()),
                "Could not retain projected MathJax texture");
        require(!gtk_picture_get_paintable(old_picture), "Canceled MathJax populated an obsolete surface");
        g_object_unref(old_picture);
        settle_viewport();
        capture_widget(window, GTK_WIDGET(table_preview(view)), directory / "mathjax-popover.png");
        check_text(editor, source);
    }
    gtk_text_view_set_editable(view, FALSE);
    require(editor_reveal(editor, authored_offset(source, "Item")), "Could not reveal read-only projected table");
    grid = expect_table(editor, "Item");
    require(GTK_IS_LABEL(gtk_grid_get_child_at(grid, 1, 1)), "Read-only projected source exposed an editable table cell");
    check_text(editor, source);
    std::ofstream retained_source(directory / "source.md", std::ios::binary);
    retained_source.write(source.data(), source.size());
    require(bool(retained_source), "Could not retain final rich paragraph source");
    std::ofstream receipt(directory / "state.txt");
    receipt << "softEndings=2\nnativeLogicalLines=8\nsourceExact=true\nreadOnly=true\nmathjax="
            << (node && helper ? "rendered-after-adjacent-input" : "not-run") << '\n';
    require(bool(receipt), "Could not retain rich paragraph state");
    std::cout << "GTK rich previews retained source mappings through folded prose, adjacent edits, Undo and resize\n";
}
#endif

void await_document_coordinates(GtkWidget *editor) {
    if (!editor) return;
    DocumentCoordinates index(nullptr, hick_editor_projection_close);
    const auto deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    do {
        index = editor_capture_document_coordinates(editor);
        if (!index) { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
    } while (!index && g_get_monotonic_time() < deadline);
    require(index && hick_editor_projection_matches(index.get(), editor_snapshot(editor)), "Accessible source coordinates did not become ready");
}

void check_accessible_granularity(GtkWindow *window, const std::filesystem::path &directory, bool short_corpus = false, bool logical_only = false, bool unwrapped = false, bool separator_rows = false, int cursor_gaps = 0) {
#if GTK_CHECK_VERSION(4, 22, 0)
    require(gtk_check_version(4, 22, 0) == nullptr, "Accessible granularity replay needs GTK 4.22");
    std::string source = "lead café 🐝\r\n";
    for (int n = 0; n < 1792; ++n) source += "Word e\u0301 🐝. אבג 日本語! ";
    source += "\r\nafter\r\n";
    if (separator_rows) {
        source = logical_only ? "lead café 🐝\r\n\u2029" : "lead café 🐝\r\n";
        for (int n = 0; n < 1792; ++n) source += "Word e\u0301 🐝. אבג 日本語! \u2028next\u2029end \u2028\u2029";
        source += "\r\nafter\r\n";
    }
    if (cursor_gaps) {
        source = "lead café 🐝\r\n";
        for (int n = 0; n < 64; ++n) {
            if (cursor_gaps == 1) source += std::string(128, 'x') + " ";
            source += "A";
            for (int mark = 0; mark < 1025; ++mark) source += "\u0301";
            source += " ";
        }
        source += "\r\nafter\r\n";
    }
    if (short_corpus) source = "  word,, next. Two!?\r\n"
        "e\u0301 A\u030a 🐝 👩\u200d💻 🇺🇸.\r\n"
        "مرحبا 12-34 (אבג) 日本語 中文。\r\n"
        "ภาษาไทย — quoted!?\r\n"
        "one\u2028two\u2029three\r\n\r\n";
    const PointerText fixture(source);
    const auto length = size_t(g_utf8_strlen(fixture.display.c_str(), fixture.display.size()));
    std::vector<unsigned int> probes{0, 5, 10, 11, 12, 16, 18, unsigned(length / 2), unsigned(length - 3), unsigned(length)};
    const auto paragraph_base = unsigned(g_utf8_strlen(fixture.display.data(), fixture.display.find('\n') + 1));
    for (unsigned local : {253, 254, 255, 256, 257, 258, 509, 510, 511, 512, 513, 514, 767, 768, 769})
        probes.push_back(paragraph_base + local);
    if (cursor_gaps) {
        for (unsigned local : {0, 1, 62, 63, 64, 65, 126, 127, 128, 129, 510, 511, 512, 513, 1023, 1024, 1025, 1026, 1027})
            probes.push_back(paragraph_base + local);
    }
    if (separator_rows) {
        for (unsigned point = paragraph_base; point < paragraph_base + 160; ++point) probes.push_back(point);
        for (unsigned point = unsigned(length / 2) - 40; point <= unsigned(length / 2) + 40; ++point) probes.push_back(point);
        for (unsigned point = unsigned(length) - 80; point <= length; ++point) probes.push_back(point);
    }
    std::sort(probes.begin(), probes.end()); probes.erase(std::unique(probes.begin(), probes.end()), probes.end());
    if (short_corpus) { probes.clear(); for (size_t at = 0; at <= length; ++at) probes.push_back(unsigned(at)); }
    struct Result { bool queried; unsigned int start, end; std::string text; bool operator==(const Result &) const = default; };
    std::vector<Result> stock;
    bool passed = true;
    for (bool embedded : {false, true}) {
        auto *editor = embedded ? mount(window, source) : nullptr;
        const auto wrap = unwrapped ? GTK_WRAP_NONE : GTK_WRAP_WORD_CHAR;
        auto *view = editor ? editor_text_view(editor) : mount_stock_view(window, fixture.display, wrap);
        if (editor) editor_set_native_wrap(editor, wrap);
        await_document_coordinates(editor);
        auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
        require(api->get_contents && api->get_contents_at && api->set_caret_position, "Granularity API is incomplete");
        if (editor) require(editor_reveal(editor, fixture.native_source.back()), "Could not reveal granularity source tail");
        else require(api->set_caret_position(accessible, length), "Stock granularity tail was refused");
        const auto deadline = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
        do { settle_viewport(); } while (g_get_monotonic_time() < deadline);
        const auto stem = std::string(embedded ? "embedded" : "stock");
        capture_ready_frame(window, GTK_WIDGET(view), directory / (stem + ".png"));
        if (editor) {
            if (auto *activate = api->get_contents(accessible, 0, 0)) g_bytes_unref(activate);
            const auto until = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
            bool ready = false;
            do {
                while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
                ready = failure == nullptr; g_free(failure);
            } while (!ready && g_get_monotonic_time() < until);
            require(ready, "Whole-source display cache did not become ready");
        }
        if (!short_corpus && !separator_rows && editor) {
            const auto ready_deadline = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
            bool ready = false;
            do {
                unsigned first = 0, last = 0;
                const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents_at(accessible,
                    unsigned(length / 2), GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &first, &last), g_bytes_unref);
                ready = bool(bytes);
                if (!ready) { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
            } while (!ready && g_get_monotonic_time() < ready_deadline);
            require(ready, "Oversized logical boundaries did not become ready");
        }
        const auto before = editor ? editor_source_selection(editor).value() : SourceSelection{length, length};
        auto *horizontal = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
        auto *vertical = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
        const auto before_x = gtk_adjustment_get_value(horizontal), before_y = gtk_adjustment_get_value(vertical);
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> contents(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        require(bool(contents), "Granularity interface returned no text");
        gsize size = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(contents.get(), &size));
        if (size && data[size - 1] == '\0') --size;
        const auto advertised = size_t(g_utf8_strlen(data, size));
        if (editor) {
            for (const auto &[begin, end] : std::vector<std::pair<unsigned, unsigned>>{
                {0, 0}, {0, 1}, {255, 257}, {256, 256}, {511, 513},
                {unsigned(length - 1), G_MAXUINT}, {G_MAXUINT, G_MAXUINT}, {257, 255}}) {
                const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> slice(api->get_contents(accessible, begin, end), g_bytes_unref);
                require(bool(slice), "Prepared text slice was unavailable");
                gsize count = 0; const auto *observed = static_cast<const char *>(g_bytes_get_data(slice.get(), &count));
                const auto first = std::min<size_t>(begin, length), last = std::min<size_t>(end, length);
                const auto *a = g_utf8_offset_to_pointer(fixture.display.data(), first);
                const auto *b = g_utf8_offset_to_pointer(fixture.display.data(), std::max(first, last));
                require(count == size_t(b - a) && std::string_view(observed, count) == std::string_view(a, b - a),
                    "Prepared text sparse-boundary slice differed from source");
                if (count) require(observed == data + (a - fixture.display.data()), "Prepared text slice copied the requested bytes");
            }
        }
        const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
        size_t index = 0;
        for (const auto &[name, granularity] : std::vector<std::pair<const char *, GtkAccessibleTextGranularity>>{
            {"character", GTK_ACCESSIBLE_TEXT_GRANULARITY_CHARACTER}, {"word", GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD},
            {"sentence", GTK_ACCESSIBLE_TEXT_GRANULARITY_SENTENCE}, {"line", GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE},
            {"paragraph", GTK_ACCESSIBLE_TEXT_GRANULARITY_PARAGRAPH}})
            if ((!logical_only || granularity != GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE)
                && (!separator_rows || logical_only || granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE)) for (auto probe : probes) {
            Result result{probe <= advertised, 0, 0, {}};
            const auto began = g_get_monotonic_time();
            if (result.queried) {
                std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents_at(accessible, probe, granularity, &result.start, &result.end), g_bytes_unref);
                if (!bytes && embedded && !short_corpus && granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE) {
                    const auto until = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
                    do {
                        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                        bytes.reset(api->get_contents_at(accessible, probe, granularity, &result.start, &result.end));
                    } while (!bytes && g_get_monotonic_time() < until);
                }
                result.queried = bool(bytes);
                if (bytes) {
                    gsize count = 0; const auto *text = static_cast<const char *>(g_bytes_get_data(bytes.get(), &count));
                    if (count && text[count - 1] == '\0') --count;
                    if (count) result.text.assign(text, count);
                }
            }
            const auto elapsed = g_get_monotonic_time() - began;
            if (!embedded) stock.push_back(result);
            const auto &expected = stock.at(index++);
            const bool matches = result.queried && result == expected;
            passed = matches && passed;
            const auto group = std::string(name) + "-" + std::to_string(probe);
            g_key_file_set_boolean(receipt.get(), group.c_str(), "queried", result.queried);
            g_key_file_set_int64(receipt.get(), group.c_str(), "queryUs", elapsed);
            g_key_file_set_boolean(receipt.get(), group.c_str(), "matches", matches);
            g_key_file_set_uint64(receipt.get(), group.c_str(), "start", result.start);
            g_key_file_set_uint64(receipt.get(), group.c_str(), "end", result.end);
            g_key_file_set_string(receipt.get(), group.c_str(), "text", result.text.c_str());
        }
        settle_viewport();
        const auto after_x = gtk_adjustment_get_value(horizontal), after_y = gtk_adjustment_get_value(vertical);
        g_key_file_set_double(receipt.get(), "reading", "beforeX", before_x);
        g_key_file_set_double(receipt.get(), "reading", "beforeY", before_y);
        g_key_file_set_double(receipt.get(), "reading", "afterX", after_x);
        g_key_file_set_double(receipt.get(), "reading", "afterY", after_y);
        require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr), "Could not retain granularity results");
        require(std::abs(after_x - before_x) < 0.001 && std::abs(after_y - before_y) < 0.001,
            "Accessible text queries moved the native reading position");
        if (editor) {
            check_text(editor, source);
            const auto after = editor_source_selection(editor).value();
            require(after.anchor == before.anchor && after.caret == before.caret, "Accessible text queries moved the source selection");
            if (!logical_only && !short_corpus) {
                using Bytes = std::unique_ptr<GBytes, decltype(&g_bytes_unref)>;
                const auto point = unsigned(length / 2);
                unsigned first = 0, last = 0;
                const Bytes held(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, &first, &last), g_bytes_unref);
                require(bool(held), "Current visual row cache disappeared");
                const auto indent = gtk_text_view_get_indent(view);
                gtk_text_view_set_indent(view, indent + 13);
                const Bytes stale(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!stale, "Changed indent reused stale visual rows");
                gtk_text_view_set_indent(view, indent);
                const auto check_original = [&] {
                    unsigned begin = 0, end = 0;
                    const Bytes restored(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, &begin, &end), g_bytes_unref);
                    require(restored && begin == first && end == last && g_bytes_equal(restored.get(), held.get()),
                        "Obsolete indent worker displaced the current visual cache");
                };
                check_original();
                const auto until = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
                bool ready = false;
                do {
                    while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                    auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
                    ready = failure == nullptr; g_free(failure);
                } while (!ready && g_get_monotonic_time() < until);
                require(ready, "Obsolete visual-row worker left accessibility busy");
                check_original();
                auto *tag = gtk_text_buffer_create_tag(native(editor), nullptr, "weight", PANGO_WEIGHT_BOLD, nullptr);
                const Bytes tagged(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!tagged, "Tag-bearing buffer claimed base-style visual parity");
                gtk_text_tag_table_remove(gtk_text_buffer_get_tag_table(native(editor)), tag);
                check_original();
                g_signal_emit_by_name(view, "preedit-changed", "候補");
                const Bytes composing_row(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!composing_row, "Provisional composition reused committed visual rows");
                const Bytes composing_text(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
                gsize composing_count = 0;
                const auto *composing_data = static_cast<const char *>(g_bytes_get_data(composing_text.get(), &composing_count));
                require(std::string_view(composing_data, composing_count) == fixture.display,
                    "Provisional row refusal hid committed readable text");
                g_signal_emit_by_name(view, "preedit-changed", "");
                check_text(editor, source); check_original();
                g_key_file_set_boolean(receipt.get(), "visualCache", "preeditRowRefusedTextReadable", TRUE);
                const auto line_at = [&](unsigned point, unsigned &begin, unsigned &end) -> Bytes {
                    const auto until = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
                    do {
                        Bytes bytes(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, &begin, &end), g_bytes_unref);
                        auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
                        const bool ready = failure == nullptr; g_free(failure);
                        if (bytes && ready) return bytes;
                        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                    } while (g_get_monotonic_time() < until);
                    throw std::runtime_error("Current visual rows did not become ready");
                };
                gtk_text_view_set_indent(view, indent + 13);
                const Bytes queued(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!queued, "Could not queue stale-source row request");
                require(editor_reveal(editor, 0), "Could not reveal visual-cache prefix edit");
                g_signal_emit_by_name(view, "insert-at-cursor", "Z"); check_text(editor, "Z" + source);
                gtk_text_view_set_indent(view, indent);
                const Bytes obsolete(api->get_contents_at(accessible, point + 1, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!obsolete, "Changed source exposed obsolete visual rows");
                unsigned shifted_first = 0, shifted_last = 0;
                const Bytes cold_text(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
                require(cold_text && g_bytes_get_size(cold_text.get()) == 0,
                    "Unavailable current text exposed an obsolete whole-source cache");
                const auto shifted = line_at(point + 1, shifted_first, shifted_last);
                const Bytes shifted_text(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
                gsize shifted_size = 0;
                const auto *shifted_data = static_cast<const char *>(g_bytes_get_data(shifted_text.get(), &shifted_size));
                require(std::string(shifted_data, shifted_size) == "Z" + fixture.display,
                    "Edited whole-source display cache was stale or mispatched");
                require(shifted_first == first + 1 && shifted_last == last + 1 && g_bytes_equal(shifted.get(), held.get()),
                    "Prefix edit visual rows were stale or misbased");
                require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Visual-cache prefix Undo unavailable");
                check_text(editor, source);
                const auto undone = line_at(point, shifted_first, shifted_last);
                require(shifted_first == first && shifted_last == last && g_bytes_equal(undone.get(), held.get()),
                    "Visual-cache prefix Undo did not restore row coordinates");
                g_key_file_set_boolean(receipt.get(), "visualCache", "sourceEditUndoRanges", TRUE);
                g_key_file_set_boolean(receipt.get(), "visualCache", "indentInvalidated", TRUE);
                g_key_file_set_boolean(receipt.get(), "visualCache", "obsoleteIndentRejected", TRUE);
                g_key_file_set_boolean(receipt.get(), "visualCache", "taggedBufferRefused", TRUE);
                gtk_text_view_set_indent(view, indent + 13);
                const Bytes closing(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, nullptr, nullptr), g_bytes_unref);
                require(!closing, "Could not queue close-pending visual rows");
                auto *unexpected = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, TRUE);
                const bool pending = unexpected == nullptr; g_free(unexpected);
                require(pending, "Closing visual-row request was not pending");
                gsize retained_count = 0;
                const auto *retained_data = static_cast<const char *>(g_bytes_get_data(held.get(), &retained_count));
                const std::string retained_text(retained_data, retained_count);
                GWeakRef root_weak, view_weak;
                g_weak_ref_init(&root_weak, G_OBJECT(editor)); g_weak_ref_init(&view_weak, G_OBJECT(view));
                const auto close_requested = g_get_monotonic_time();
                g_printerr("ROW_CLOSE request_us=%" G_GINT64_FORMAT "\n", close_requested);
                gtk_window_set_child(window, nullptr);
                const auto alive = [](GWeakRef &weak) {
                    auto *value = g_weak_ref_get(&weak); if (value) g_object_unref(value); return value != nullptr;
                };
                const auto release_until = g_get_monotonic_time() + 2 * G_TIME_SPAN_SECOND;
                while ((alive(root_weak) || alive(view_weak)) && g_get_monotonic_time() < release_until) {
                    while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                }
                const bool released = !alive(root_weak) && !alive(view_weak);
                const auto native_released = g_get_monotonic_time();
                g_printerr("ROW_CLOSE released_us=%" G_GINT64_FORMAT "\n", native_released);
                g_key_file_set_int64(receipt.get(), "visualCache", "closeRequestedUs", close_requested);
                g_key_file_set_int64(receipt.get(), "visualCache", "nativeReleasedUs", native_released);
                g_weak_ref_clear(&root_weak); g_weak_ref_clear(&view_weak);
                retained_data = static_cast<const char *>(g_bytes_get_data(held.get(), &retained_count));
                require(released && std::string(retained_data, retained_count) == retained_text,
                    "Pending visual rows retained a native widget or invalidated held bytes");
                gsize whole_count = 0;
                const auto *whole_data = static_cast<const char *>(g_bytes_get_data(contents.get(), &whole_count));
                require(std::string(whole_data, whole_count) == fixture.display,
                    "Held whole-source text depended on editor lifetime or later revisions");
                g_key_file_set_boolean(receipt.get(), "displayCache", "sparseSlicesAndRetainedText", TRUE);
                g_key_file_set_boolean(receipt.get(), "displayCache", "editedCurrentText", TRUE);
                // Allow the queued completion to run after both native weak roots expire.
                // The external trace audit must observe discard and balanced task release.
                if (separator_rows) {
                    const auto deliver_until = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
                    do { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
                    while (!std::filesystem::exists(directory / "release-observed") && g_get_monotonic_time() < deliver_until);
                    require(std::filesystem::exists(directory / "release-observed"),
                        "External driver did not observe close-pending row release");
                } else {
                    const auto deliver_until = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
                    do { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
                    while (g_get_monotonic_time() < deliver_until);
                }
                g_key_file_set_boolean(receipt.get(), "visualCache", "closedWhilePending", TRUE);
                g_key_file_set_boolean(receipt.get(), "visualCache", "heldRowsAfterClose", TRUE);
                require(g_key_file_save_to_file(receipt.get(), (directory / "embedded.ini").c_str(), nullptr), "Could not save visual cache checks");
            }
            if (logical_only) {
                using Bytes = std::unique_ptr<GBytes, decltype(&g_bytes_unref)>;
                const auto word_at = [&](unsigned point, unsigned &first, unsigned &last) -> Bytes {
                    const auto until = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
                    do {
                        Bytes bytes(api->get_contents_at(accessible, point, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &first, &last), g_bytes_unref);
                        auto *unexpected = gtk_test_accessible_check_state(GTK_ACCESSIBLE(accessible), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
                        const bool ready = unexpected == nullptr; g_free(unexpected);
                        if (bytes && ready) return bytes;
                        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                    } while (g_get_monotonic_time() < until);
                    throw std::runtime_error("Edited paragraph semantics did not become ready");
                };
                const auto text_of = [](GBytes *bytes) {
                    gsize size = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes, &size));
                    if (size && data[size - 1] == '\0') --size;
                    return std::string(data, size);
                };
                unsigned old_first = 0, old_last = 0, next_first = 0, next_last = 0;
                auto original_word = word_at(unsigned(length / 2), old_first, old_last);
                const auto original_text = text_of(original_word.get());
                const auto *original_pointer = g_bytes_get_data(original_word.get(), nullptr);
                require(editor_reveal(editor, 0), "Could not place prefix edit before cached paragraph");
                g_signal_emit_by_name(view, "insert-at-cursor", "Z"); check_text(editor, "Z" + source);
                auto shifted = word_at(unsigned(length / 2 + 1), next_first, next_last);
                require(next_first == old_first + 1 && next_last == old_last + 1 && text_of(shifted.get()) == original_text
                    && g_bytes_get_data(shifted.get(), nullptr) == original_pointer, "Untouched paragraph payload was rebuilt or misbased after prefix edit");
                require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Prefix cache edit Undo unavailable");
                check_text(editor, source);
                auto restored = word_at(unsigned(length / 2), next_first, next_last);
                require(next_first == old_first && next_last == old_last && text_of(restored.get()) == original_text
                    && g_bytes_get_data(restored.get(), nullptr) == original_pointer, "Prefix Undo did not retain the proven paragraph payload");
                HickEditorRange paragraph;
                require(hick_editor_line_utf16(editor_snapshot(editor), 1, &paragraph) == HICK_EDITOR_OK, "Could not find cached paragraph source");
                size_t paragraph_base = 0;
                auto coordinates = editor_capture_document_coordinates(editor);
                require(coordinates && hick_editor_projection_from_utf16(coordinates.get(), paragraph.start, &paragraph_base) == HICK_EDITOR_OK,
                    "Could not map cached paragraph head");
                unsigned head_first = 0, head_last = 0;
                auto head = word_at(unsigned(paragraph_base), head_first, head_last);
                const auto head_text = text_of(head.get());
                require(editor_reveal(editor, paragraph.start), "Could not place edit inside cached paragraph");
                g_signal_emit_by_name(view, "insert-at-cursor", "Q");
                auto edited = source; edited.insert(edited.find('\n') + 1, "Q"); check_text(editor, edited);
                auto changed = word_at(unsigned(paragraph_base), next_first, next_last);
                require(next_first == head_first && next_last == head_last + 1 && text_of(changed.get()) == "Q" + head_text
                    && g_bytes_get_data(changed.get(), nullptr) != g_bytes_get_data(head.get(), nullptr),
                    "Changed paragraph reused stale logical analysis");
                require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Paragraph cache edit Undo unavailable");
                check_text(editor, source);
                auto original_head = word_at(unsigned(paragraph_base), next_first, next_last);
                require(next_first == head_first && next_last == head_last && text_of(original_head.get()) == head_text,
                    "Changed paragraph Undo did not restore logical ranges");
                g_key_file_set_boolean(receipt.get(), "edits", "prefixSharedPayload", TRUE);
                g_key_file_set_boolean(receipt.get(), "edits", "prefixUndoSharedPayload", TRUE);
                g_key_file_set_boolean(receipt.get(), "edits", "insideEditRebuiltPayload", TRUE);
                const auto split_byte = source.find(cursor_gaps ? "A" : "Word", source.size() / 2);
                size_t split_source = 0, split_scalar = 0;
                require(split_byte != std::string::npos
                    && hick_editor_byte_to_utf16(editor_snapshot(editor), split_byte, &split_source) == HICK_EDITOR_OK,
                    "Could not place paragraph split");
                coordinates = editor_capture_document_coordinates(editor);
                require(coordinates && hick_editor_projection_from_utf16(coordinates.get(), split_source, &split_scalar) == HICK_EDITOR_OK,
                    "Could not map paragraph split");
                unsigned split_first = 0, split_last = 0;
                auto split_word = word_at(unsigned(split_scalar), split_first, split_last);
                const auto split_text = text_of(split_word.get());
                require(editor_reveal(editor, split_source), "Could not reveal paragraph split");
                g_signal_emit_by_name(view, "insert-at-cursor", "\n");
                auto divided = source; divided.insert(split_byte, "\r\n"); check_text(editor, divided);
                auto right_word = word_at(unsigned(split_scalar + 1), next_first, next_last);
                require(next_first == split_first + 1 && next_last == split_last + 1 && text_of(right_word.get()) == split_text,
                    "Split paragraph did not produce correct logical ranges");
                require(editor_reveal(editor, split_source + 2), "Could not reveal paragraph join");
                g_signal_emit_by_name(view, "backspace"); check_text(editor, source);
                auto joined_word = word_at(unsigned(split_scalar), next_first, next_last);
                require(next_first == split_first && next_last == split_last && text_of(joined_word.get()) == split_text,
                    "Joined paragraph did not rebuild correct logical ranges");
                require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Paragraph join Undo unavailable");
                check_text(editor, divided);
                right_word = word_at(unsigned(split_scalar + 1), next_first, next_last);
                require(next_first == split_first + 1 && next_last == split_last + 1 && text_of(right_word.get()) == split_text,
                    "Paragraph join Undo lost its split ranges");
                require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Paragraph split Undo unavailable");
                check_text(editor, source);
                joined_word = word_at(unsigned(split_scalar), next_first, next_last);
                require(next_first == split_first && next_last == split_last && text_of(joined_word.get()) == split_text,
                    "Paragraph split Undo lost its joined ranges");
                g_key_file_set_boolean(receipt.get(), "edits", "splitJoinUndoRanges", TRUE);
                coordinates.reset();
                auto *context = gtk_text_view_get_ltr_context(view);
                auto *original_language = pango_context_get_language(context);
                const std::string original = original_language ? pango_language_to_string(original_language) : "";
                const auto alternate = original == "fr" ? "ja" : "fr";
                const auto revision = editor_capture_source(editor);
                pango_context_set_language(context, pango_language_from_string(alternate));
                unsigned first = 0, last = 0;
                const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> stale(api->get_contents_at(accessible,
                    unsigned(length / 2), GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &first, &last), g_bytes_unref);
                require(!stale, "Old language boundaries remained available after a context change");
                auto *unexpected = gtk_test_accessible_check_state(GTK_ACCESSIBLE(accessible), GTK_ACCESSIBLE_STATE_BUSY, TRUE);
                const bool requested = unexpected == nullptr; g_free(unexpected);
                require(requested, "Changed language did not mark semantic preparation busy");
                // Revert before GTK can admit the alternate-language worker.
                // The already-valid original cache must become ready at once.
                pango_context_set_language(context, original_language);
                const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> resumed(api->get_contents_at(accessible,
                    unsigned(length / 2), GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &first, &last), g_bytes_unref);
                require(bool(resumed), "Reverted language did not reuse its valid cached boundaries");
                unexpected = gtk_test_accessible_check_state(GTK_ACCESSIBLE(accessible), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
                const bool ready = unexpected == nullptr; g_free(unexpected);
                require(ready, "Cached original language stayed busy behind obsolete work");
                require(hick_editor_snapshot_matches(revision.get(), editor_snapshot(editor)), "Language preparation changed source revision");
                g_key_file_set_string(receipt.get(), "language", "original", original.c_str());
                g_key_file_set_string(receipt.get(), "language", "temporary", alternate);
                g_key_file_set_boolean(receipt.get(), "language", "cachedReversionReady", TRUE);
                const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> held(api->get_contents_at(accessible,
                    unsigned(length / 2), GTK_ACCESSIBLE_TEXT_GRANULARITY_PARAGRAPH, &first, &last), g_bytes_unref);
                require(bool(held), "Cached paragraph returned no retained bytes");
                gsize count = 0;
                const auto *data = static_cast<const char *>(g_bytes_get_data(held.get(), &count));
                const std::string expected(data, count);
                require(paragraph.end - paragraph.start > 32768 && (separator_rows || count > 32768),
                    "Retained paragraph did not exercise an oversized source-line payload");
                g_key_file_set_uint64(receipt.get(), "lifetime", "retainedBytes", count);
                g_key_file_set_uint64(receipt.get(), "lifetime", "sourceLineUtf16", paragraph.end - paragraph.start);
                GWeakRef weak; g_weak_ref_init(&weak, G_OBJECT(editor));
                gtk_window_set_child(window, nullptr);
                const auto alive = [&] { auto *value = g_weak_ref_get(&weak); if (value) g_object_unref(value); return value != nullptr; };
                const auto release_deadline = g_get_monotonic_time() + 2 * G_TIME_SPAN_SECOND;
                while (alive() && g_get_monotonic_time() < release_deadline) {
                    while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
                }
                const bool released = !alive(); g_weak_ref_clear(&weak);
                data = static_cast<const char *>(g_bytes_get_data(held.get(), &count));
                require(released && std::string(data, count) == expected, "Retained paragraph bytes depended on a live editor");
                g_key_file_set_boolean(receipt.get(), "lifetime", "retainedParagraphAfterClose", TRUE);
                require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr), "Could not retain paragraph lifetime result");
            }
        } else require(api->get_caret_position(accessible) == length, "Stock queries moved the document caret");
    }
    require(passed, "GTK source character/word/sentence/line/paragraph queries differ from stock");
#else
    throw std::runtime_error("Accessible granularity replay requires GTK 4.22");
#endif
}

void check_accessible_live_cache(GtkWindow *window, const std::filesystem::path &input, const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(GDK_WINDOWING_X11)
    require(std::filesystem::create_directory(directory), "Supply a new live-cache directory");
    std::ifstream file(input, std::ios::binary); require(bool(file), "Could not read live-cache input");
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    require(source.size() >= 1000000, "Live-cache witness needs a large input");
    std::string expected; expected.reserve(source.size());
    for (size_t n = 0; n < source.size(); ++n) {
        if (source[n] == '\r' && n + 1 < source.size() && source[n + 1] == '\n') { expected += '\n'; ++n; }
        else if (source[n] == '\r') expected += "␍";
        else if (source[n] == 0) expected += "␀";
        else expected += source[n];
    }
    const auto scalar_count = g_utf8_strlen(expected.data(), expected.size());
    require(scalar_count >= 0 && guint64(scalar_count) + 2 < G_MAXUINT, "Live-cache input exceeds native scalar coordinates");
    auto *editor = mount(window, source); auto *view = editor_text_view(editor);
    editor_set_native_wrap(editor, GTK_WRAP_NONE);
    require(GDK_IS_X11_DISPLAY(gtk_widget_get_display(GTK_WIDGET(view))), "Live-cache key replay requires X11");
    gtk_widget_grab_focus(GTK_WIDGET(view));
    auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
    await_document_coordinates(editor);
    if (auto *activate = api->get_contents(accessible, 0, 0)) g_bytes_unref(activate);
    const auto nonbusy = [&] {
        auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
        const bool ready = failure == nullptr; g_free(failure); return ready;
    };
    const auto warm_until = g_get_monotonic_time() + 30 * G_TIME_SPAN_SECOND;
    while (!nonbusy() && g_get_monotonic_time() < warm_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(nonbusy(), "Initial accessibility preparation did not finish");
    const auto text_is = [&](const std::string &prefix) {
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        if (!bytes) return false;
        gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes.get(), &count));
        return count == prefix.size() + expected.size() && std::string_view(data, prefix.size()) == prefix
            && std::string_view(data + prefix.size(), count - prefix.size()) == expected;
    };
    require(text_is(""), "Initial whole-source cache was not exact");
    require(editor_reveal(editor, 0), "Could not reveal live-cache input position");
    const auto original_units = hick_editor_utf16_length(editor_snapshot(editor));
    {
        auto *surface = gtk_native_get_surface(GTK_NATIVE(window));
        require(GDK_IS_X11_SURFACE(surface), "No native X11 surface");
        std::ofstream ready(directory / "ready.json");
        ready << "{\"window\":" << gdk_x11_surface_get_xid(surface) << ",\"inputBytes\":" << source.size() << "}\n";
        require(bool(ready), "Could not announce live-cache window");
    }
    struct Pulse { gint64 last, maximum = 0; size_t count = 0; } pulse{g_get_monotonic_time()};
    const auto timer = g_timeout_add(5, +[](gpointer value) -> gboolean {
        auto &pulse = *static_cast<Pulse *>(value); const auto now = g_get_monotonic_time();
        pulse.maximum = std::max(pulse.maximum, now - pulse.last); pulse.last = now; ++pulse.count;
        return G_SOURCE_CONTINUE;
    }, &pulse);
    const auto began = g_get_monotonic_time();
    g_signal_emit_by_name(view, "insert-at-cursor", "Z");
    const auto action_done = g_get_monotonic_time();
    const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> cold(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
    require(cold && g_bytes_get_size(cold.get()) == 0, "Pending input exposed obsolete whole-source text");
    const auto key_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (hick_editor_utf16_length(editor_snapshot(editor)) == original_units + 1 && g_get_monotonic_time() < key_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const auto observed = g_get_monotonic_time();
    require(hick_editor_utf16_length(editor_snapshot(editor)) == original_units + 2, "Real key did not update source exactly once");
    const auto selected = editor_source_selection(editor).value();
    require(selected.anchor == 2 && selected.caret == 2, "Real key left unexpected source selection");
    require(!nonbusy(), "Real key was observed after accessibility preparation finished");
    GtkTextIter first, last; gtk_text_buffer_get_start_iter(native(editor), &first); last = first;
    gtk_text_iter_forward_chars(&last, 2);
    const std::unique_ptr<char, decltype(&g_free)> visible(gtk_text_buffer_get_text(native(editor), &first, &last, TRUE), g_free);
    require(visible && std::string_view(visible.get()) == "Zx", "Native readable content did not show the real key");
    g_printerr("REAL_KEY observed_us=%" G_GINT64_FORMAT " source_units=%zu caret=%zu\n", observed,
        hick_editor_utf16_length(editor_snapshot(editor)), selected.caret);
    auto *clock = gtk_widget_get_frame_clock(GTK_WIDGET(view)); require(clock, "No native frame clock");
    gint64 painted = 0;
    const auto paint_handler = g_signal_connect_after(clock, "after-paint", G_CALLBACK(+[](GdkFrameClock *, gpointer value) {
        *static_cast<gint64 *>(value) = g_get_monotonic_time();
    }), &painted);
    gtk_widget_queue_draw(GTK_WIDGET(view));
    const auto paint_until = g_get_monotonic_time() + 500 * G_TIME_SPAN_MILLISECOND;
    while (!painted && g_get_monotonic_time() < paint_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    g_signal_handler_disconnect(clock, paint_handler);
    require(painted > observed, "No native paint followed the real key");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "during.png");
    const auto captured = g_get_monotonic_time();
    require(!nonbusy(), "Native key capture happened after preparation finished");
    g_printerr("REAL_KEY capture_us=%" G_GINT64_FORMAT " after_paint_us=%" G_GINT64_FORMAT "\n", captured, painted);
    const auto text_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (!text_is("Zx") && g_get_monotonic_time() < text_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const auto text_ready = g_get_monotonic_time();
    require(text_is("Zx") && !nonbusy(), "Current text waited for logical paragraph analysis");
    g_printerr("REAL_KEY text_ready_us=%" G_GINT64_FORMAT "\n", text_ready);
    const auto row_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    bool row_ready = false;
    do {
        unsigned first = 0, last = 0;
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> row(api->get_contents_at(accessible,
            unsigned(scalar_count / 2 + 2), GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE, &first, &last), g_bytes_unref);
        if (row) {
            gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(row.get(), &count));
            require(first == 0 && last == unsigned(scalar_count + 2) && count == expected.size() + 2
                && std::string_view(data, 2) == "Zx" && std::string_view(data + 2, count - 2) == expected,
                "Independent unwrapped row differed from the current source");
            row_ready = true;
        }
        if (!row_ready) { while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000); }
    } while (!row_ready && g_get_monotonic_time() < row_until);
    const auto row_ready_at = g_get_monotonic_time();
    require(row_ready && !nonbusy(), "Visual LINE waited for logical paragraph analysis");
    g_printerr("REAL_KEY row_ready_us=%" G_GINT64_FORMAT "\n", row_ready_at);
    const auto final_until = g_get_monotonic_time() + 30 * G_TIME_SPAN_SECOND;
    while (!nonbusy() && g_get_monotonic_time() < final_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const auto admitted = g_get_monotonic_time(); pulse.maximum = std::max(pulse.maximum, admitted - pulse.last);
    g_source_remove(timer);
    require(nonbusy() && text_is("Zx"), "Latest accessible text was not admitted exactly");
    check_text(editor, "Zx" + source);
    const auto after = editor_source_selection(editor).value();
    require(after.anchor == 2 && after.caret == 2, "Capability admission moved the real-key selection");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    g_key_file_set_uint64(receipt.get(), "input", "bytes", source.size());
    char *hash = g_compute_checksum_for_data(G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(source.data()), source.size());
    g_key_file_set_string(receipt.get(), "input", "sha256", hash); g_free(hash);
    g_key_file_set_int64(receipt.get(), "run", "prefixActionUs", action_done - began);
    g_key_file_set_int64(receipt.get(), "run", "realKeyObservedUs", observed);
    g_key_file_set_int64(receipt.get(), "run", "realKeyCaptureUs", captured);
    g_key_file_set_int64(receipt.get(), "run", "currentTextReadyUs", text_ready);
    g_key_file_set_int64(receipt.get(), "run", "currentRowReadyUs", row_ready_at);
    g_key_file_set_boolean(receipt.get(), "result", "independentUnwrappedRowExact", TRUE);
    g_key_file_set_int64(receipt.get(), "run", "throughCurrentTextUs", text_ready - began);
    g_key_file_set_int64(receipt.get(), "run", "afterPaintUs", painted);
    g_key_file_set_int64(receipt.get(), "run", "throughCurrentAdmissionUs", admitted - began);
    g_key_file_set_int64(receipt.get(), "run", "heartbeatMaxGapUs", pulse.maximum);
    g_key_file_set_uint64(receipt.get(), "run", "heartbeatCount", pulse.count);
    g_key_file_set_boolean(receipt.get(), "result", "nativeAndSourceExact", TRUE);
    g_key_file_set_boolean(receipt.get(), "result", "currentCacheAndSelectionExact", TRUE);
    require(g_key_file_save_to_file(receipt.get(), (directory / "live.ini").c_str(), nullptr), "Could not retain real-key result");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "current.png");
#else
    throw std::runtime_error("Live accessibility input needs GTK 4.22 and X11");
#endif
}

void check_accessible_logical_close(GtkWindow *window, const std::filesystem::path &input, const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0)
    require(std::filesystem::create_directory(directory), "Supply a new logical-close directory");
    std::ifstream file(input, std::ios::binary); require(bool(file), "Could not read logical-close input");
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    require(source.size() >= 1000000, "Logical-close witness needs a large input");
    std::string expected; expected.reserve(source.size());
    for (size_t n = 0; n < source.size(); ++n) {
        if (source[n] == '\r' && n + 1 < source.size() && source[n + 1] == '\n') { expected += '\n'; ++n; }
        else if (source[n] == '\r') expected += "␍";
        else if (source[n] == 0) expected += "␀";
        else expected += source[n];
    }
    auto *editor = mount(window, source); auto *view = editor_text_view(editor);
    const auto selection = editor_source_selection(editor).value();
    auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(GTK_ACCESSIBLE_TEXT(view));
    await_document_coordinates(editor);
    std::unique_ptr<GBytes, decltype(&g_bytes_unref)> held(nullptr, g_bytes_unref);
    const auto text_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    do {
        held.reset(api->get_contents(GTK_ACCESSIBLE_TEXT(view), 0, G_MAXUINT));
        if (held && g_bytes_get_size(held.get()) == expected.size()) break;
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    } while (g_get_monotonic_time() < text_until);
    const auto exact = [&] {
        if (!held) return false;
        gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(held.get(), &count));
        return count == expected.size() && std::string_view(data, count) == expected;
    };
    require(exact(), "Current text did not become available before close");
    { std::ofstream ready(directory / "ready.json"); ready << "{\"inputBytes\":" << source.size() << "}\n"; }
    const auto request_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (!std::filesystem::exists(directory / "close-request") && g_get_monotonic_time() < request_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(std::filesystem::exists(directory / "close-request"), "No external close request during logical work");
    auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, TRUE);
    const bool pending = failure == nullptr; g_free(failure);
    require(pending, "Logical analysis completed before the close request");
    check_text(editor, source);
    const auto before_close = editor_source_selection(editor).value();
    require(selection.anchor == before_close.anchor && selection.caret == before_close.caret, "Text preparation moved selection");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "before-close.png");
    GWeakRef root_weak, view_weak; g_weak_ref_init(&root_weak, G_OBJECT(editor)); g_weak_ref_init(&view_weak, G_OBJECT(view));
    const auto alive = [](GWeakRef &weak) { auto *value = g_weak_ref_get(&weak); if (value) g_object_unref(value); return value != nullptr; };
    const auto requested = g_get_monotonic_time(); gtk_window_set_child(window, nullptr);
    const auto close_until = g_get_monotonic_time() + 500 * G_TIME_SPAN_MILLISECOND;
    while ((alive(root_weak) || alive(view_weak)) && g_get_monotonic_time() < close_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    const auto closed = g_get_monotonic_time(); const bool released = !alive(root_weak) && !alive(view_weak);
    g_weak_ref_clear(&root_weak); g_weak_ref_clear(&view_weak);
    require(released && exact(), "Logical work retained a native widget or invalidated held text");
    g_printerr("LOGICAL_CLOSE closed_us=%" G_GINT64_FORMAT " request_us=%" G_GINT64_FORMAT "\n", closed, requested);
    const auto release_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (!std::filesystem::exists(directory / "release-observed") && g_get_monotonic_time() < release_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(std::filesystem::exists(directory / "release-observed") && exact(), "No audited logical-task release or held text changed");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    g_key_file_set_uint64(receipt.get(), "input", "bytes", source.size());
    char *hash = g_compute_checksum_for_data(G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(source.data()), source.size());
    g_key_file_set_string(receipt.get(), "input", "sha256", hash); g_free(hash);
    g_key_file_set_int64(receipt.get(), "run", "closeRequestedUs", requested);
    g_key_file_set_int64(receipt.get(), "run", "nativeReleasedUs", closed);
    g_key_file_set_boolean(receipt.get(), "result", "nativeRootsReleased", TRUE);
    g_key_file_set_boolean(receipt.get(), "result", "retainedTextAfterTaskRelease", TRUE);
    require(g_key_file_save_to_file(receipt.get(), (directory / "close.ini").c_str(), nullptr), "Could not retain logical-close result");
#else
    throw std::runtime_error("Logical-close replay needs GTK 4.22");
#endif
}

void check_accessible_attributes(GtkWindow *window, const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0)
    std::string source = "head\r\n";
    for (int row = 0; row < 1200; ++row) source += "row café 🐝 e\u0301 0123456789 ";
    const PointerText fixture(source);
    const auto length = size_t(g_utf8_strlen(fixture.display.c_str(), fixture.display.size()));
    std::vector<std::string> stock_defaults;
    std::vector<std::vector<std::string>> stock_runs;
    bool passed = true;
    for (bool embedded : {false, true}) {
        auto *editor = embedded ? mount(window, source) : nullptr;
        auto *view = editor ? editor_text_view(editor) : mount_stock_view(window, fixture.display, GTK_WRAP_WORD_CHAR);
        if (editor) editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
        await_document_coordinates(editor);
        auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
        require(api->get_attributes && api->get_default_attributes, "Native attribute interface is incomplete");
        if (editor) require(editor_reveal(editor, fixture.native_source.back()), "Could not mount attribute tail");
        else require(api->set_caret_position(accessible, length), "Stock attribute tail was refused");
        auto until = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
        do { settle_viewport(); } while (g_get_monotonic_time() < until);
        auto *buffer = gtk_text_view_get_buffer(view); const auto count = gtk_text_buffer_get_char_count(buffer);
        require(count >= 24, "Attribute fixture is not mounted");
        GtkTextIter first, last;
        gtk_text_buffer_get_iter_at_offset(buffer, &first, count - 24);
        gtk_text_buffer_get_iter_at_offset(buffer, &last, count - 4);
        auto *bold = gtk_text_buffer_create_tag(buffer, nullptr, "weight", PANGO_WEIGHT_BOLD, nullptr);
        gtk_text_buffer_apply_tag(buffer, bold, &first, &last);
        until = g_get_monotonic_time() + 100 * G_TIME_SPAN_MILLISECOND;
        do { settle_viewport(); } while (g_get_monotonic_time() < until);
        const auto stem = std::string(embedded ? "embedded" : "stock");
        capture_ready_frame(window, GTK_WIDGET(view), directory / (stem + ".png"));
        auto *h = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)), *v = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
        const auto x = gtk_adjustment_get_value(h), y = gtk_adjustment_get_value(v);
        const auto before = editor ? editor_source_selection(editor).value() : SourceSelection{length, length};
        std::ofstream out(directory / (stem + "-attributes.txt"));
        char **names = nullptr, **values = nullptr;
        api->get_default_attributes(accessible, &names, &values);
        std::vector<std::string> defaults;
        for (size_t i = 0; names && names[i]; ++i) { require(values && values[i], "Attribute defaults are unpaired"); defaults.push_back(std::string(names[i]) + "=" + values[i]); }
        g_strfreev(names); g_strfreev(values); std::sort(defaults.begin(), defaults.end());
        if (!embedded) stock_defaults = defaults;
        passed = defaults == stock_defaults && passed;
        for (const auto &line : defaults) out << "default " << line << '\n';
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> contents(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        require(bool(contents), "Attribute interface returned no contents");
        gsize bytes = 0; const auto *text = static_cast<const char *>(g_bytes_get_data(contents.get(), &bytes));
        if (bytes && text[bytes - 1] == '\0') --bytes;
        const auto advertised = size_t(g_utf8_strlen(text, bytes));
        size_t index = 0;
        for (unsigned int at : {0u, 4u, 5u, unsigned(length - 18), unsigned(length - 10), unsigned(length)}) {
            gsize count = 0; GtkAccessibleTextRange *ranges = nullptr; names = nullptr; values = nullptr;
            const bool queried = at <= advertised;
            const bool has = queried && api->get_attributes(accessible, at, &count, &ranges, &names, &values);
            std::vector<std::string> runs;
            for (size_t i = 0; i < count; ++i) {
                require(ranges && names && names[i] && values && values[i], "Attribute run arrays are unpaired");
                runs.push_back(std::string(names[i]) + "=" + values[i] + "@" + std::to_string(ranges[i].start) + "+" + std::to_string(ranges[i].length));
            }
            g_free(ranges); g_strfreev(names); g_strfreev(values); std::sort(runs.begin(), runs.end());
            require(has == !runs.empty(), "Attribute flag and payload disagree");
            if (!embedded) { if (at == length - 18 || at == length - 10) require(!runs.empty(), "Stock styled run was not observed"); stock_runs.push_back(runs); }
            const bool matches = queried && runs == stock_runs.at(index++); passed = matches && passed;
            out << "offset=" << at << " queried=" << queried << " matches=" << matches << '\n';
            for (const auto &line : runs) out << "run " << line << '\n';
        }
        settle_viewport();
        const auto after = editor ? editor_source_selection(editor).value() : SourceSelection{api->get_caret_position(accessible), api->get_caret_position(accessible)};
        const bool preserved = before.anchor == after.anchor && before.caret == after.caret
            && std::abs(gtk_adjustment_get_value(h) - x) < 0.001 && std::abs(gtk_adjustment_get_value(v) - y) < 0.001;
        out << "readingPreserved=" << preserved << '\n'; require(bool(out), "Could not retain attribute receipt");
        passed = preserved && passed; if (editor) check_text(editor, source);
    }
    require(passed, "GTK default or source attribute runs differ from stock");
#else
    throw std::runtime_error("Attribute replay requires GTK 4.22");
#endif
}

void check_accessible_window(GtkWindow *window, const std::filesystem::path &directory, bool multiple_paragraphs = false, bool alignment_only = false) {
#if GTK_CHECK_VERSION(4, 22, 0)
    require(gtk_check_version(4, 22, 0) == nullptr, "Accessible window replay needs GTK 4.22 or newer");
    std::string source;
    for (int row = 0; row < 1200; ++row) {
        source += multiple_paragraphs ? "row café 🐝 e\u0301 אבג 日本語 0123456789 " : "row café 🐝 e\u0301 0123456789 ";
        if (multiple_paragraphs && row % 7 == 6) source += "\r\n";
    }
    const PointerText fixture(source);
    const auto expected_caret = size_t(g_utf8_strlen(fixture.display.c_str(), fixture.display.size()));
    bool passed = true;
    std::string stock_word;
    unsigned int stock_word_start = 0, stock_word_end = 0;
    GdkRectangle stock_tail{};
    std::vector<std::pair<bool, unsigned int>> stock_hits;
    std::vector<std::pair<bool, graphene_rect_t>> stock_bounds;
    for (bool embedded : {false, true}) {
        auto *editor = embedded ? mount(window, source) : nullptr;
        auto *view = editor ? editor_text_view(editor) : mount_stock_view(window, fixture.display, GTK_WRAP_WORD_CHAR);
        if (editor) editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
        await_document_coordinates(editor);
        require(GTK_IS_ACCESSIBLE_TEXT(view), "Window replay has no native accessible text");
        auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
        require(api->get_contents && api->get_contents_at && api->get_caret_position && api->set_caret_position,
            "Window accessibility API is incomplete");
        if (editor) require(editor_reveal(editor, fixture.native_source.back()), "Could not reveal accessible source tail");
        else require(api->set_caret_position(accessible, expected_caret), "Stock accessible tail was refused");
        const auto deadline = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
        do { settle_viewport(); } while (g_get_monotonic_time() < deadline);
        if (editor) require(editor_reveal(editor, fixture.native_source.back()), "Could not repeat geometry tail reveal");
        else { GtkTextIter tail; gtk_text_buffer_get_end_iter(gtk_text_view_get_buffer(view), &tail);
            gtk_text_view_scroll_to_iter(view, &tail, 0, TRUE, 0, 1); }
        const auto geometry_deadline = g_get_monotonic_time() + 300 * G_TIME_SPAN_MILLISECOND;
        do { settle_viewport(); } while (g_get_monotonic_time() < geometry_deadline);
        const auto stem = std::string(embedded ? "embedded" : "stock");
        capture_ready_frame(window, GTK_WIDGET(view), directory / (stem + ".png"));
        if (alignment_only) {
            GtkTextIter tail;
            auto *native_buffer = gtk_text_view_get_buffer(view);
            const auto local = gtk_text_buffer_get_char_count(native_buffer) - 10;
            require(local >= 0, "Tail alignment fixture was not mounted");
            gtk_text_buffer_get_iter_at_offset(native_buffer, &tail, local);
            GdkRectangle rect; gtk_text_view_get_iter_location(view, &tail, &rect);
            gtk_text_view_buffer_to_window_coords(view, GTK_TEXT_WINDOW_WIDGET, rect.x, rect.y, &rect.x, &rect.y);
            if (!embedded) stock_tail = rect;
            const auto expected_source = fixture.native_source.at(expected_caret - 10);
            const auto actual_source = editor ? editor_source_offset(editor, local) : std::optional<size_t>{expected_source};
            const bool source_matches = actual_source && *actual_source == expected_source;
            const bool matches = rect.x == stock_tail.x && rect.y == stock_tail.y
                && rect.width == stock_tail.width && rect.height == stock_tail.height;
            const bool visible = rect.y >= 0 && rect.y + rect.height <= gtk_widget_get_height(GTK_WIDGET(view));
            std::ofstream receipt(directory / (stem + "-tail.txt"));
            receipt << "xywh=" << rect.x << ',' << rect.y << ',' << rect.width << ',' << rect.height
                << "\nexpected=" << stock_tail.x << ',' << stock_tail.y << ',' << stock_tail.width << ',' << stock_tail.height
                << "\nsourceMatches=" << source_matches << "\nvisible=" << visible << "\nmatches=" << matches << '\n';
            require(bool(receipt), "Could not retain native tail alignment receipt");
            if (editor) {
                check_text(editor, source);
                const auto selection = editor_source_selection(editor).value();
                require(selection.anchor == fixture.native_source.back() && selection.caret == fixture.native_source.back(),
                    "Tail alignment moved source selection");
            }
            passed = matches && source_matches && visible && passed;
            continue;
        }
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        require(bool(bytes), "Window accessibility returned no contents");
        gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes.get(), &count));
        if (count && data[count - 1] == '\0') --count;
        const std::string actual(data, count);
        const auto before_geometry = editor ? editor_source_selection(editor).value() : SourceSelection{expected_caret, expected_caret};
        auto *geometry_h = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
        auto *geometry_v = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
        const auto geometry_x = gtk_adjustment_get_value(geometry_h), geometry_y = gtk_adjustment_get_value(geometry_v);
        size_t hit_index = 0, bounds_index = 0;
        const auto advertised = size_t(g_utf8_strlen(actual.c_str(), actual.size()));
        std::ofstream geometry(directory / (stem + "-geometry.txt"));
        std::vector<unsigned int> ranges{0, unsigned(expected_caret / 2), unsigned(expected_caret - 10)};
        for (float y : {32.f, 96.f, 160.f}) for (float x : {32.f, 180.f, 340.f}) {
            const graphene_point_t point{x, y}; unsigned int offset = G_MAXUINT;
            const bool ok = api->get_offset(accessible, &point, &offset);
            if (!embedded) stock_hits.push_back({ok, offset});
            const auto expected = stock_hits.at(hit_index++);
            const bool match = ok == expected.first && (!ok || offset == expected.second);
            geometry << "hit " << x << ' ' << y << " ok=" << ok << " offset=" << offset << " matches=" << match << '\n';
            passed = match && passed;
            if (expected.first && expected.second < expected_caret) ranges.push_back(expected.second);
        }
        for (auto offset : ranges) {
            graphene_rect_t rect{};
            const bool queried = offset + 1 <= advertised;
            const bool ok = queried && api->get_extents(accessible, offset, offset + 1, &rect);
            if (!embedded) stock_bounds.push_back({ok, rect});
            const auto expected = stock_bounds.at(bounds_index++);
            const auto &r = expected.second;
            const bool match = queried && ok && expected.first
                && std::abs(rect.origin.x - r.origin.x) < 0.001
                && std::abs(rect.origin.y - r.origin.y) < 0.001
                && std::abs(rect.size.width - r.size.width) < 0.001
                && std::abs(rect.size.height - r.size.height) < 0.001;
            geometry << "bounds " << offset << " ok=" << ok << " queried=" << queried << " xywh="
                << rect.origin.x << ',' << rect.origin.y << ',' << rect.size.width << ',' << rect.size.height
                << " expected=" << r.origin.x << ',' << r.origin.y << ',' << r.size.width << ',' << r.size.height
                << " matches=" << match << '\n';
            passed = match && passed;
        }
        settle_viewport();
        const auto after_geometry = editor ? editor_source_selection(editor).value() : SourceSelection{api->get_caret_position(accessible), api->get_caret_position(accessible)};
        const bool preserved = before_geometry.anchor == after_geometry.anchor && before_geometry.caret == after_geometry.caret
            && std::abs(gtk_adjustment_get_value(geometry_h) - geometry_x) < 0.001
            && std::abs(gtk_adjustment_get_value(geometry_v) - geometry_y) < 0.001;
        geometry << "readingPreserved=" << preserved << '\n';
        passed = preserved && passed;
        if (editor) check_text(editor, source);
        const auto caret = api->get_caret_position(accessible);
        const auto word_probe = static_cast<unsigned int>(expected_caret - 10);
        unsigned int word_start = 0, word_end = 0;
        const bool word_queried = word_probe <= size_t(g_utf8_strlen(actual.c_str(), actual.size()));
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> word_bytes(word_queried
            ? api->get_contents_at(accessible, word_probe, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &word_start, &word_end) : nullptr, g_bytes_unref);
        require(!word_queried || bool(word_bytes), "Window accessibility returned no word contents");
        gsize word_size = 0;
        const auto *word_data = word_bytes ? static_cast<const char *>(g_bytes_get_data(word_bytes.get(), &word_size)) : nullptr;
        if (word_size && word_data[word_size - 1] == '\0') --word_size;
        const std::string word = word_size ? std::string(word_data, word_size) : std::string{};
        if (!embedded) {
            require(word_start <= word_probe && word_end > word_probe && word_end <= expected_caret,
                "Stock accessible word does not contain its requested document offset");
            stock_word = word; stock_word_start = word_start; stock_word_end = word_end;
        }
        const bool word_matches = word_queried && word == stock_word && word_start == stock_word_start && word_end == stock_word_end;
        std::ofstream(directory / (stem + "-word.txt"), std::ios::binary) << word;
        const auto head = editor ? editor_source_offset(editor, 0).value() : 0;
        int prefix = 0;
        while (editor && prefix < gtk_text_buffer_get_char_count(gtk_text_view_get_buffer(view))
            && editor_source_offset(editor, prefix + 1).value() == head) ++prefix;
        std::ofstream(directory / (stem + "-actual.txt"), std::ios::binary) << actual;
        std::ofstream(directory / (stem + "-expected.txt"), std::ios::binary) << fixture.display;
        const bool accepted = api->set_caret_position(accessible, 0); settle_viewport();
        const auto selected = editor ? editor_source_selection(editor) : std::optional<SourceSelection>{SourceSelection{api->get_caret_position(accessible), api->get_caret_position(accessible)}};
        require(bool(selected), "Window source selection remained busy");
        if (editor) check_text(editor, source);
        const bool contents_match = actual == fixture.display;
        const bool caret_matches = caret == expected_caret;
        const bool head_matches = accepted && selected->anchor == 0 && selected->caret == 0;
        std::ofstream receipt(directory / (stem + ".ini"));
        receipt << "expectedScalars=" << expected_caret << "\nactualScalars=" << g_utf8_strlen(actual.c_str(), actual.size())
                << "\nsourceHead=" << head << "\ncontextScalars=" << prefix << "\naccessibleCaret=" << caret
                << "\ncontentsMatch=" << contents_match << "\ncaretMatches=" << caret_matches
                << "\nheadAccepted=" << accepted << "\nheadSourceAnchor=" << selected->anchor << "\nheadSourceCaret=" << selected->caret
                << "\nheadMatches=" << head_matches << "\nwordProbe=" << word_probe
                << "\nwordQueried=" << word_queried << "\nwordStart=" << word_start << "\nwordEnd=" << word_end << "\nwordMatches=" << word_matches << '\n';
        require(bool(receipt), "Could not retain accessible window receipt");
        passed = contents_match && caret_matches && head_matches && word_matches && passed;
    }
    require(passed, alignment_only ? "GTK source EOF alignment differs from stock"
        : "GTK accessible window does not expose whole source text, word ranges, geometry and source-coordinate caret actions");
#else
    throw std::runtime_error("Accessible window replay requires GTK 4.22 headers and runtime");
#endif
}

void check_accessible_text(GtkWindow *window, const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0)
    require(gtk_check_version(4, 22, 0) == nullptr, "GTK accessible selection replay needs runtime 4.22 or newer");
    const std::string source = "one café 🐝 e\u0301 אבג\r\nsecond\r\n";
    const std::string display = "one café 🐝 e\u0301 אבג\nsecond\n";
    struct State {
        std::string text;
        unsigned caret;
        std::vector<std::pair<size_t, size_t>> selections;
        bool operator==(const State &) const = default;
    };
    const auto replay = [&](GtkTextView *view, GtkWidget *editor, const char *profile) {
        require(GTK_IS_ACCESSIBLE_TEXT(view), "GTK view does not expose accessible text");
        auto *accessible = GTK_ACCESSIBLE_TEXT(view);
        auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
        require(api->get_contents && api->get_selection && api->get_caret_position
                && api->set_caret_position && api->set_selection, "GTK accessible text has incomplete query or selection support");
        std::vector<State> states;
        const auto capture = [&] {
            settle_viewport();
            await_document_coordinates(editor);
            const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
            require(bool(bytes), "GTK accessibility returned no text");
            gsize count = 0;
            const auto *text = static_cast<const char *>(g_bytes_get_data(bytes.get(), &count));
            // GTK may include one trailing terminator in its byte container.
            if (count && text[count - 1] == '\0') --count;
            State state{std::string(text, count), api->get_caret_position(accessible), {}};
            GtkAccessibleTextRange *ranges = nullptr;
            gsize n = 0;
            const auto selected = api->get_selection(accessible, &n, &ranges);
            require(selected == (n > 0), "GTK accessibility selection presence disagrees with its ranges");
            for (gsize i = 0; i < n; ++i) state.selections.emplace_back(ranges[i].start, ranges[i].length);
            g_free(ranges);
            const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
            g_key_file_set_string(receipt.get(), "accessible", "text", state.text.c_str());
            g_key_file_set_int64(receipt.get(), "accessible", "caretScalars", state.caret);
            g_key_file_set_int64(receipt.get(), "accessible", "rangeCount", state.selections.size());
            for (size_t i = 0; i < state.selections.size(); ++i) {
                const auto key = "range" + std::to_string(i);
                g_key_file_set_string(receipt.get(), "accessible", key.c_str(),
                    (std::to_string(state.selections[i].first) + ":" + std::to_string(state.selections[i].second)).c_str());
            }
            const auto stem = std::string(profile) + "-" + std::to_string(states.size() + 1);
            require(g_key_file_save_to_file(receipt.get(), (directory / (stem + ".ini")).c_str(), nullptr),
                    "Could not retain GTK accessibility state");
            capture_text_view(window, view, directory / (stem + ".png"));
            states.push_back(std::move(state));
        };
        require(api->set_caret_position(accessible, 0), "GTK accessibility refused the known source head before coordinate readiness");
        await_document_coordinates(editor);
        require(api->set_caret_position(accessible, 0), "GTK accessibility refused the source head");
        capture();
        GtkAccessibleTextRange selection{4, 6};
        require(api->set_selection(accessible, 0, &selection), "GTK accessibility refused a Unicode selection");
        capture();
        require(states.back().selections == std::vector<std::pair<size_t, size_t>>{{4, 6}},
                "GTK accessibility did not retain the requested range");
        g_signal_emit_by_name(view, "backspace");
        g_signal_emit_by_name(view, "insert-at-cursor", "X");
        capture();
        const auto from = g_utf8_offset_to_pointer(source.c_str(), 4) - source.c_str();
        const auto to = g_utf8_offset_to_pointer(source.c_str(), 10) - source.c_str();
        auto replaced = source;
        replaced.replace(from, to - from, "X");
        if (editor) check_text(editor, replaced);
        const auto end = static_cast<unsigned>(g_utf8_strlen(states.back().text.c_str(), -1));
        require(api->set_caret_position(accessible, end), "GTK accessibility refused the source tail");
        g_signal_emit_by_name(view, "insert-at-cursor", "!");
        capture();
        if (editor) check_text(editor, replaced + "!");
        return states;
    };
    auto *stock = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_text_view_set_monospace(stock, TRUE);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(stock), display.data(), display.size());
    mount_widget(window, GTK_WIDGET(stock));
    const auto baseline = replay(stock, nullptr, "stock");
    auto *editor = mount(window, source);
    const auto embedded = replay(editor_text_view(editor), editor, "rust");
    require(baseline == embedded, "GTK accessible text, caret or selection differs from the stock control");
    const std::string wide_source = "one café 🐝 " + std::string(180, 'w') + "\r\nsecond\r\n";
    for (const auto horizontal : {0.0, 80.0, -1.0}) {
        const bool edge = horizontal < 0;
        auto *history = mount(window, wide_source);
        auto *view = editor_text_view(history);
        auto *accessible = GTK_ACCESSIBLE_TEXT(view);
        auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
        const unsigned caret = edge ? 180 : horizontal == 0 ? 4 : 20;
        await_document_coordinates(history);
        require(api->set_caret_position(accessible, caret), "Could not place accessible history caret");
        settle_viewport();
        auto *adjustment = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
        if (edge) gtk_text_view_scroll_mark_onscreen(view, gtk_text_buffer_get_insert(gtk_text_view_get_buffer(view)));
        else gtk_adjustment_set_value(adjustment, horizontal);
        settle_viewport();
        require(edge || std::abs(gtk_adjustment_get_value(adjustment) - horizontal) < .5,
                "Could not establish the horizontal history viewport");
        const auto require_visible_caret = [&] {
            GtkTextIter insert;
            GdkRectangle cursor, visible;
            gtk_text_buffer_get_iter_at_mark(gtk_text_view_get_buffer(view), &insert,
                                            gtk_text_buffer_get_insert(gtk_text_view_get_buffer(view)));
            gtk_text_view_get_cursor_locations(view, &insert, &cursor, nullptr);
            gtk_text_view_get_visible_rect(view, &visible);
            require(cursor.x >= visible.x && cursor.x < visible.x + visible.width
                    && cursor.y >= visible.y && cursor.y < visible.y + visible.height,
                    "GTK history left its previously visible caret outside the viewport");
        };
        require_visible_caret();
        auto edited = wide_source;
        edited.insert(g_utf8_offset_to_pointer(wide_source.c_str(), caret) - wide_source.c_str(), "z");
        g_signal_emit_by_name(view, "insert-at-cursor", "z");
        if (edge) gtk_text_view_scroll_mark_onscreen(view, gtk_text_buffer_get_insert(gtk_text_view_get_buffer(view)));
        settle_viewport();
        check_text(history, edited);
        require_visible_caret();
        for (const auto backward : {true, false, true}) {
            require(gtk_widget_activate_action(GTK_WIDGET(view), backward ? "text.undo" : "text.redo", nullptr),
                    "Could not invoke accessible history action");
            settle_viewport();
            check_text(history, backward ? wide_source : edited);
            require(edge || std::abs(gtk_adjustment_get_value(adjustment) - horizontal) < .5,
                    "GTK history moved the horizontal reading position");
            require_visible_caret();
        }
        capture_text_view(window, view, directory / (edge ? "history-edge.png" : horizontal == 0 ? "history-origin.png" : "history-panned.png"));
    }
    std::cout << "Matched four GTK accessible-text states, Unicode range setters and source-mapped edits against GtkTextView\n";
#else
    throw std::runtime_error("This accessible selection replay requires GTK 4.22 headers and runtime");
#endif
}

// A prototype must implement the explicit worker barrier; a missing worker fails.
void check_accessible_index_lifecycle(GtkWindow *window, const std::filesystem::path &directory,
                                      std::string_view scenario) {
    require(scenario == "current" || scenario == "stale" || scenario == "closed" || scenario == "detached", "Unknown index lifecycle scenario");
    require(std::filesystem::create_directory(directory), "Supply a new lifecycle directory");
    const auto barrier = std::filesystem::absolute(directory).string();
    g_setenv("HICKORY_A11Y_INDEX_BARRIER", barrier.c_str(), TRUE);
    const auto wait = [&](auto predicate, const char *message) {
        const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        while (!predicate() && g_get_monotonic_time() < deadline) {
            if (!g_main_context_iteration(nullptr, FALSE)) g_usleep(1000);
        }
        require(predicate(), message);
    };
    std::string original = "head\r\n🐝e\u0301 body\r\n";
    for (int row = 0; row < 80; ++row) original += "row " + std::to_string(row) + "\r\n";
    auto *editor = mount(window, original);
    auto *view = editor_text_view(editor);
    struct ObservedView {
        GWeakRef value;
        explicit ObservedView(GtkTextView *view) { g_weak_ref_init(&value, view); }
        ~ObservedView() { g_weak_ref_clear(&value); }
    } weak(view);
    require(editor_reveal(editor, 0), "Could not position lifecycle insertion");
    g_signal_emit_by_name(view, "insert-at-cursor", "x");
    wait([&] { return std::filesystem::exists(directory / "started"); }, "Index worker did not reach its barrier");
    std::string expected = "x" + original;
    if (scenario == "stale") {
        g_signal_emit_by_name(view, "insert-at-cursor", "y");
        expected = "xy" + original;
    }
    check_text(editor, expected);
    { std::ofstream source(directory / "source-checked.md", std::ios::binary); source.write(expected.data(), expected.size()); require(bool(source), "Could not save checked source"); }
    settle_viewport();
    auto *horizontal = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
    auto *vertical = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view));
    gtk_adjustment_set_value(vertical, 80);
    settle_viewport();
    capture_ready_frame(window, GTK_WIDGET(view), directory / "before.png");
    const auto selected = editor_source_selection(editor).value();
    const auto x = gtk_adjustment_get_value(horizontal), y = gtk_adjustment_get_value(vertical);
    require(y >= 40, "Lifecycle replay did not establish an off-caret reading position");
    const bool closing = scenario == "closed" || scenario == "detached";
    std::unique_ptr<GtkTextView, decltype(&g_object_unref)> retained_view(
        scenario == "detached" ? GTK_TEXT_VIEW(g_object_ref(view)) : nullptr, g_object_unref);
    if (closing) {
        gtk_window_set_child(window, nullptr);
        if (scenario == "detached") {
            wait([&] { return !g_object_get_data(G_OBJECT(view), "hick-editor-gtk"); }, "Detached view retained its editor owner");
        } else wait([&] {
            auto *live = g_weak_ref_get(&weak.value);
            if (live) g_object_unref(live);
            return !live;
        }, "Closing the editor retained its native text view");
    }
    { std::ofstream release(directory / "release"); release << "continue\n"; require(bool(release), "Could not release index worker"); }
    wait([&] { return std::filesystem::exists(directory / "completed"); }, "Released index worker did not finish");
    std::ifstream completed(directory / "completed");
    std::string result; completed >> result;
    const auto wanted = scenario == "current" ? "accepted" : scenario == "stale" ? "stale" : scenario == "detached" ? "owner-gone" : "gone";
    bool source_preserved = true, selection_preserved = true, reading_preserved = true, attached_current = false, attached_present = false;
    if (!closing) {
        check_text(editor, expected);
        source_preserved = hick_editor_snapshot_equal_bytes(editor_snapshot(editor),
            reinterpret_cast<const uint8_t *>(expected.data()), expected.size());
        const auto after = editor_source_selection(editor).value();
        selection_preserved = selected.anchor == after.anchor && selected.caret == after.caret;
        reading_preserved = std::abs(gtk_adjustment_get_value(horizontal) - x) < 0.001
            && std::abs(gtk_adjustment_get_value(vertical) - y) < 0.001;
        const auto *attached = static_cast<HickEditorSnapshot *>(g_object_get_data(G_OBJECT(view), "hickory-a11y-index-source"));
        attached_present = attached;
        attached_current = attached && hick_editor_snapshot_matches(attached, editor_snapshot(editor));
        capture_ready_frame(window, GTK_WIDGET(view), directory / "after.png");
    }
    if (scenario == "detached") {
        retained_view.reset();
        wait([&] {
            auto *live = g_weak_ref_get(&weak.value);
            if (live) g_object_unref(live);
            return !live;
        }, "Releasing the detached native view did not expire its weak reference");
    }
    const bool passed = result == wanted && !std::filesystem::exists(directory / "expired")
        && source_preserved && selection_preserved && reading_preserved
        && (scenario != "current" || attached_current) && (scenario != "stale" || !attached_present);
    std::ofstream receipt(directory / "lifecycle.txt");
    receipt << "scenario=" << scenario << "\ncallback=" << result << "\nexpectedCallback=" << wanted
        << "\nattachedPresent=" << attached_present << "\nattachedCurrent=" << attached_current << "\nsourcePreserved=" << source_preserved
        << "\nselectionPreserved=" << selection_preserved << "\nreadingPreserved=" << reading_preserved
        << "\nanchorBefore=" << selected.anchor << "\ncaretBefore=" << selected.caret
        << "\nhorizontalBefore=" << x << "\nverticalBefore=" << y << "\npassed=" << passed << '\n';
    receipt.close();
    require(passed, "GTK accessibility index lifecycle admission failed");
}

void check_capture_readiness(GtkWindow *window, const std::filesystem::path &directory) {
    auto *view = mount_stock_view(window, "capture readiness café 🐝\n", GTK_WRAP_WORD_CHAR);
    gtk_widget_set_visible(GTK_WIDGET(view), FALSE); settle_viewport();
    g_idle_add(+[](gpointer data) -> gboolean {
        gtk_widget_set_visible(GTK_WIDGET(data), TRUE); return G_SOURCE_REMOVE;
    }, view);
    const auto [wait, attempts] = capture_ready_frame(window, GTK_WIDGET(view), directory / "ready.png");
    require(attempts > 1, "Capture readiness did not exercise a pending native frame");
    GtkTextIter first, last; auto *buffer = gtk_text_view_get_buffer(view);
    gtk_text_buffer_get_bounds(buffer, &first, &last);
    const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
    require(text && std::string_view(text.get()) == "capture readiness café 🐝\n", "Waiting for capture changed native text");
    gtk_widget_set_visible(GTK_WIDGET(view), FALSE); settle_viewport();
    bool refused = false;
    const auto began = g_get_monotonic_time();
    try { capture_ready_frame(window, GTK_WIDGET(view), directory / "unavailable.png"); }
    catch (const std::runtime_error &error) { refused = std::string_view(error.what()) == "GTK frame remained unavailable for 500 ms"; }
    const auto elapsed = g_get_monotonic_time() - began;
    require(refused && elapsed >= 500 * G_TIME_SPAN_MILLISECOND && elapsed < 2 * G_TIME_SPAN_SECOND
        && !std::filesystem::exists(directory / "unavailable.png"), "Unavailable capture did not fail within its bound");
    std::ofstream receipt(directory / "readiness.ini");
    receipt << "readyAttempts=" << attempts << "\nreadyWaitUs=" << wait << "\nunavailableWaitUs=" << elapsed << "\nrefused=1\n";
}

void check_ime_lifecycle(GtkWindow* window) {
    const std::string source = "one café 🐝\r\nlast";
    const auto context_for = [](GtkTextView* view) {
        GtkIMContext* context = nullptr;
        const std::unique_ptr<GListModel, decltype(&g_object_unref)> controllers(gtk_widget_observe_controllers(GTK_WIDGET(view)), g_object_unref);
        for (guint i = 0; i < g_list_model_get_n_items(controllers.get()); ++i) {
            const std::unique_ptr<GObject, decltype(&g_object_unref)> item(G_OBJECT(g_list_model_get_item(controllers.get(), i)), g_object_unref);
            if (GTK_IS_EVENT_CONTROLLER_KEY(item.get())) context = gtk_event_controller_key_get_im_context(GTK_EVENT_CONTROLLER_KEY(item.get()));
            if (context) break;
        }
        require(context, "GTK has no public native IM context");
        return context;
    };
    auto* editor = mount(window, source);
    auto* view = editor_text_view(editor);
    auto* buffer = native(editor);
    auto* context = context_for(view);
    const auto selected = [&] {
        const auto value = editor_source_selection(editor);
        return value && value->anchor == 4 && value->caret == 8;
    };
    unsigned composition_step = 0;
    const auto start = [&] {
        ++composition_step;
        // Finish the previous simulated history/PRIMARY gesture before selecting
        // again; an old server ownership-release notification can clear a newer
        // selection if both gestures are deliberately issued in one C++ stack.
        finish_native_gesture(GTK_WIDGET(view));
        GtkTextIter first, last;
        gtk_text_buffer_get_iter_at_offset(buffer, &first, 4);
        gtk_text_buffer_get_iter_at_offset(buffer, &last, 8);
        gtk_text_buffer_select_range(buffer, &last, &first);
        finish_native_gesture(GTK_WIDGET(view));
        if (!selected()) {
            const auto value = editor_source_selection(editor);
            throw std::runtime_error("Could not select GTK IME source at lifecycle step " + std::to_string(composition_step)
                + " (" + (value ? std::to_string(value->anchor) + ":" + std::to_string(value->caret) : "busy") + ")");
        }
        const auto before = editor_capture_source(editor);
        g_signal_emit_by_name(context, "preedit-start");
        // Exercise GTK's selection preparation, not a synthesized service event.
        gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
        require(hick_editor_snapshot_matches(before.get(), editor_snapshot(editor)) && selected(),
                "Native composition preparation published a source revision or lost selection");
        require(!editor_source_offset(editor, 0), "Private native draft exposed a stale source offset map");
        return before;
    };
    const auto readonly = start();
    gtk_text_view_set_editable(view, FALSE);
    g_signal_emit_by_name(context, "commit", "🐝");
    settle_viewport();
    require(hick_editor_snapshot_matches(readonly.get(), editor_snapshot(editor)),
            "A pending IME commit bypassed readonly");
    require(selected(), "A refused IME commit changed its source selection");
    gtk_text_view_set_editable(view, TRUE);
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    require(hick_editor_snapshot_matches(readonly.get(), editor_snapshot(editor)), "A refused IME commit added source history");
    require(editor_source_offset(editor, 0) == 0, "IME refusal did not restore source mapping");
    start();
    g_signal_emit_by_name(context, "preedit-end");
    g_signal_emit_by_name(context, "commit", "🐝");
    settle_viewport();
    check_text(editor, "one 🐝 🐝\r\nlast");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    check_text(editor, source);
    require(selected(), "One IME Undo did not restore its selected source");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.redo", nullptr);
    check_text(editor, "one 🐝 🐝\r\nlast");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    start();
    g_signal_emit_by_name(context, "commit", "🐝");
    g_signal_emit_by_name(context, "commit", "!");
    settle_viewport();
    check_text(editor, "one 🐝! 🐝\r\nlast");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    check_text(editor, source);
    const auto cancelled = start();
    g_signal_emit_by_name(context, "preedit-end");
    settle_viewport();
    require(hick_editor_snapshot_matches(cancelled.get(), editor_snapshot(editor)) && selected(),
            "IME cancellation changed source identity or selection");
    const auto retained = start();
    g_signal_emit_by_name(context, "preedit-end");
    gtk_window_set_child(window, nullptr);
    settle_viewport();
    require(hick_editor_snapshot_equal_bytes(retained.get(), reinterpret_cast<const uint8_t*>(source.data()), source.size()),
            "Destroying a pending composition damaged its retained source");
    std::cout << "Verified GTK IME readonly refusal, end-before-commit, single Undo/Redo, cancellation identity, busy mapping and pending-close lifetime\n";
}

std::string ime_json(std::string_view value) {
    std::string result = "\"";
    for (const unsigned char byte : value) {
        if (byte == '"' || byte == '\\') { result += '\\'; result += char(byte); }
        else if (byte < 32) { char escaped[7]; g_snprintf(escaped, sizeof escaped, "\\u%04x", unsigned(byte)); result += escaped; }
        else result += char(byte);
    }
    return result + '"';
}

#ifdef GDK_WINDOWING_X11
int service_ime_client(const std::string& profile, const std::filesystem::path& directory, const char* endpoint = nullptr, uint32_t actor = 0) {
    require(profile == "stock" || profile == "rust" || profile == "rust-prose" || profile == "rust-code" || profile == "stock-wide" || profile == "rust-wide" || profile == "stock-wide-wrapped" || profile == "rust-wide-wrapped" || profile == "stock-lines-wrapped" || profile == "rust-lines-wrapped", "Unknown GTK service IME profile");
    require(std::filesystem::create_directory(directory), "Use a fresh GTK service IME directory");
    require(gtk_init_check() && GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Run GTK service IME on private X11");
    const bool stock_profile = profile.starts_with("stock");
    const bool wide = profile.find("-wide") != std::string::npos;
    const bool wrapped = profile.ends_with("-wrapped");
    require(!wide || !endpoint, "The wide service IME fixture is standalone");
    const std::string prose = "one café 🐝 with alpha, beta, gamma, delta, epsilon, zeta, eta, theta, iota, kappa, lambda.";
    std::string prefix;
    if (wide) for (int repeat = 0; repeat < 15000; ++repeat) prefix += "α🐝 ";
    if (profile.find("-lines") != std::string::npos)
        for (int row = 0; row < 1400; ++row) prefix += "row café 🐝 e\u0301 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ\r\n";
    std::string suffix;
    if (wide) {
        for (int block = 0; suffix.size() < 60000; ++block) suffix += "block " + std::to_string(block) + " " + std::string(48, 'b') + " ";
        suffix.resize(60000);
    }
    const std::string source = prefix + prose + suffix + "\r\nsecond line\r\n";
    auto display = source;
    for (std::size_t at = 0; (at = display.find("\r\n", at)) != std::string::npos;) display.erase(at, 1);
    auto* window = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(window, 320, 216);
    gtk_window_set_title(window, ("Hickory GTK IME " + profile).c_str());
    require(!endpoint || !stock_profile, "A stock control cannot join a Hickory room");
    GtkWidget* editor = stock_profile ? nullptr
        : endpoint ? create_collaborative_editor(actor) : create_editor(source);
    require(stock_profile || editor, "Could not create GTK IME editor");
    auto* view = editor ? editor_text_view(editor) : GTK_TEXT_VIEW(gtk_text_view_new());
    auto* buffer = gtk_text_view_get_buffer(view);
    if (!editor) {
        gtk_text_buffer_set_text(buffer, display.data(), display.size());
        gtk_text_buffer_set_enable_undo(buffer, TRUE);
        gtk_text_view_set_monospace(view, TRUE);
    }
    if (wrapped && !editor) {
        auto *scroll = gtk_scrolled_window_new();
        gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(view));
        gtk_window_set_child(window, scroll);
    } else gtk_window_set_child(window, editor ? editor : GTK_WIDGET(view));
    if (profile == "rust-prose") editor_set_prose_wrap(editor, true);
    if (profile == "rust-code") editor_set_code_wrap(editor, true);
    if (wrapped) {
        if (editor) editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
        else gtk_text_view_set_wrap_mode(view, GTK_WRAP_WORD_CHAR);
    }
    gtk_window_present(window);
    gtk_widget_grab_focus(GTK_WIDGET(view));
    settle_viewport();
#ifdef HICK_EDITOR_GTK_ROOMS
    if (endpoint) {
        require(editor_join_room(editor, endpoint), "Could not join IME room");
        await_room(editor, editor);
        await_text(editor, source);
    }
#else
    require(!endpoint, "The IME room replay requires collaboration and rooms");
#endif
    struct State {
        GtkWindow* window; GtkTextView* view; GtkTextBuffer* buffer; GtkWidget* editor;
        std::filesystem::path directory; std::string profile, source;
        GMainLoop* loop; int serial = 0; std::string error;
        std::vector<std::string> events, keys, insertions;
        uint32_t actor = 0;
    } state{window, view, buffer, editor, directory, profile, source, g_main_loop_new(nullptr, FALSE)};
    state.actor = actor;
    const auto save = [](const std::filesystem::path& path, const std::string& text) {
        require(g_file_set_contents_full(path.c_str(), text.data(), text.size(), G_FILE_SET_CONTENTS_CONSISTENT, 0600, nullptr), "Could not save GTK service IME receipt");
    };
    g_signal_connect(view, "preedit-changed", G_CALLBACK(+[](GtkTextView*, const char* text, gpointer data) {
        auto& state = *static_cast<State*>(data);
        state.events.push_back("{\"preedit\":" + ime_json(text ? text : "") + ",\"commit\":\"\"}");
    }), &state);
    g_signal_connect(buffer, "insert-text", G_CALLBACK(+[](GtkTextBuffer*, GtkTextIter*, gchar* text, gint length, gpointer data) {
        static_cast<State*>(data)->insertions.push_back(ime_json(std::string_view(text, length)));
    }), &state);
    auto* keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
    g_signal_connect(keys, "key-pressed", G_CALLBACK(+[](GtkEventControllerKey* controller, guint key, guint, GdkModifierType, gpointer data) -> gboolean {
        auto* event = gtk_event_controller_get_current_event(GTK_EVENT_CONTROLLER(controller));
        static_cast<State*>(data)->keys.push_back("{\"key\":" + std::to_string(key) + ",\"serverEvent\":" + (event && gdk_event_get_surface(event) ? "true" : "false") + "}");
        return FALSE;
    }), &state);
    gtk_widget_add_controller(GTK_WIDGET(view), keys);
    auto* surface = gtk_native_get_surface(GTK_NATIVE(window));
    save(directory / "ready.json", "{\"window\":" + std::to_string(gdk_x11_surface_get_xid(surface)) + ",\"source\":" + ime_json(source)
        + ",\"selectionStart\":" + (wide ? "60004" : "4") + ",\"selectionEnd\":" + (wide ? "60008" : "8") + "}");
    const auto poll = g_timeout_add(10, +[](gpointer data) -> gboolean {
        auto& state = *static_cast<State*>(data);
        try {
            const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> command(g_key_file_new(), g_key_file_unref);
            if (!g_key_file_load_from_file(command.get(), (state.directory / "command.ini").c_str(), G_KEY_FILE_NONE, nullptr)) return G_SOURCE_CONTINUE;
            const auto serial = g_key_file_get_integer(command.get(), "command", "serial", nullptr);
            if (serial <= state.serial) return G_SOURCE_CONTINUE;
            state.serial = serial;
            const std::unique_ptr<gchar, decltype(&g_free)> action(g_key_file_get_string(command.get(), "command", "action", nullptr), g_free);
            if (action && std::string_view(action.get()) == "quit") { g_main_loop_quit(state.loop); return G_SOURCE_CONTINUE; }
            if (action && std::string_view(action.get()) == "select") {
                GtkTextIter first, last;
                const bool wide = state.profile.find("-wide") != std::string::npos;
                if (wide && state.editor) {
                    require(editor_reveal(state.editor, 60004), "Could not reveal the distant IME selection");
                    g_signal_emit_by_name(state.view, "move-cursor", GTK_MOVEMENT_LOGICAL_POSITIONS, 4, TRUE);
                } else {
                    gtk_text_buffer_get_iter_at_offset(state.buffer, &first, wide ? 45004 : 4);
                    gtk_text_buffer_get_iter_at_offset(state.buffer, &last, wide ? 45008 : 8);
                    gtk_text_buffer_select_range(state.buffer, &last, &first);
                    if (wide) gtk_text_view_scroll_to_mark(state.view, gtk_text_buffer_get_insert(state.buffer), 0, TRUE, .5, 0);
                }
            }
            if (action && std::string_view(action.get()) == "resize") gtk_window_set_default_size(state.window, 640, 280);
            if (action && std::string_view(action.get()) == "pan-resize") {
                if (state.editor) gtk_adjustment_set_value(editor_source_columns(state.editor), 90000);
                gtk_window_set_default_size(state.window, 640, 280);
            }
#ifdef HICK_EDITOR_GTK_ROOMS
            if (action && std::string_view(action.get()) == "peer-edit") {
                require(state.actor && editor_reveal(state.editor, 0), "Could not reveal peer prefix");
                g_signal_emit_by_name(state.view, "insert-at-cursor", "Peer ");
                finish_native_gesture(state.editor);
                require(editor_reveal(state.editor, hick_editor_utf16_length(editor_snapshot(state.editor)) - 2), "Could not reveal peer suffix");
                g_signal_emit_by_name(state.view, "insert-at-cursor", "!");
                finish_native_gesture(state.editor);
            }
            if (action && std::string_view(action.get()) == "offline") editor_suspend_room(state.editor);
            if (action && std::string_view(action.get()) == "online") editor_resume_room(state.editor);
#endif
            settle_viewport();
            const auto [capture_wait, capture_attempts] = capture_ready_frame(state.window, GTK_WIDGET(state.view),
                state.directory / ("frame-" + std::to_string(serial) + ".png"));
            GtkTextIter first, last, caret, anchor;
            gtk_text_buffer_get_bounds(state.buffer, &first, &last);
            const std::unique_ptr<gchar, decltype(&g_free)> text(gtk_text_buffer_get_text(state.buffer, &first, &last, TRUE), g_free);
            const auto utf16 = [](const char* text, glong length = -1) {
                glong units = 0; auto* value = g_utf8_to_utf16(text, length, nullptr, &units, nullptr); g_free(value); return std::size_t(units);
            };
            gtk_text_buffer_get_iter_at_mark(state.buffer, &caret, gtk_text_buffer_get_insert(state.buffer));
            gtk_text_buffer_get_iter_at_mark(state.buffer, &anchor, gtk_text_buffer_get_selection_bound(state.buffer));
            const auto offset = [&](const GtkTextIter& iterator) { return utf16(text.get(), g_utf8_offset_to_pointer(text.get(), gtk_text_iter_get_offset(&iterator)) - text.get()); };
            GdkRectangle visible;
            GtkTextIter visible_native;
            gtk_text_view_get_visible_rect(state.view, &visible);
            gtk_text_view_get_iter_at_location(state.view, &visible_native, visible.x, visible.y);
            GdkRectangle caret_rect;
            gtk_text_view_get_cursor_locations(state.view, &caret, &caret_rect, nullptr);
            GdkRectangle character_buffer, character_window;
            gtk_text_view_get_iter_location(state.view, &caret, &character_buffer);
            character_window = character_buffer;
            gtk_text_view_buffer_to_window_coords(state.view, GTK_TEXT_WINDOW_WIDGET,
                character_buffer.x, character_buffer.y, &character_window.x, &character_window.y);
            const graphene_point_t point{float(character_window.x), float(character_window.y)};
            graphene_point_t window_point;
            require(gtk_widget_compute_point(GTK_WIDGET(state.view), GTK_WIDGET(state.window), &point, &window_point),
                "Could not map native character bounds into the window");
            character_window.x = int(window_point.x); character_window.y = int(window_point.y);
            const bool character_visible = character_buffer.x >= visible.x && character_buffer.y >= visible.y
                && character_buffer.x + character_buffer.width <= visible.x + visible.width
                && character_buffer.y + character_buffer.height <= visible.y + visible.height;

            const auto rectangle_json = [](const GdkRectangle& value) {
                return "[" + std::to_string(value.x) + "," + std::to_string(value.y) + ","
                    + std::to_string(value.width) + "," + std::to_string(value.height) + "]";
            };
            auto selection = SourceSelection{offset(anchor), offset(caret)};
            auto source = std::string(text.get());
            if (state.editor) {
                const auto* snapshot = editor_snapshot(state.editor);
                HickEditorRange range;
                require(hick_editor_utf8_range(snapshot, 0, hick_editor_utf16_length(snapshot), &range) == HICK_EDITOR_OK, "Could not map GTK IME source");
                source.resize(range.end);
                require(hick_editor_read_utf8(snapshot, 0, range.end, reinterpret_cast<uint8_t*>(source.data()), source.size()) == HICK_EDITOR_OK, "Could not read GTK IME source");
                const auto selected = editor_source_selection(state.editor);
                require(selected.has_value(), "GTK IME source selection was unavailable"); selection = *selected;
            }
            int rows = 1; auto row = first;
            while (gtk_text_view_forward_display_line(state.view, &row) && !gtk_text_iter_is_end(&row)) ++rows;
            const auto array = [](const auto& values) { std::string result = "["; for (const auto& value : values) { if (result.size() > 1) result += ','; result += value; } return result + ']'; };
            std::string room = "null", peer = "null";
#ifdef HICK_EDITOR_GTK_ROOMS
            if (state.actor) {
                if (const auto status = editor_room_state(state.editor)) room = std::to_string(static_cast<int>(*status));
                if (const auto selection = editor_peer_selection(state.editor, state.actor == 10001 ? 10002 : 10001))
                    peer = "[" + std::to_string(selection->anchor) + "," + std::to_string(selection->caret) + "]";
            }
#endif
            const auto source_head = state.editor ? editor_source_offset(state.editor, 0) : std::optional<size_t>{0};
            int context_scalars = 0;
            while (state.editor && source_head && context_scalars < gtk_text_buffer_get_char_count(state.buffer)
                && editor_source_offset(state.editor, context_scalars + 1) == source_head) ++context_scalars;
            const auto json = "{\"serial\":" + std::to_string(serial) + ",\"source\":" + ime_json(source) + ",\"nativeText\":" + ime_json(text.get())
                + ",\"sourceHead\":" + (source_head ? std::to_string(*source_head) : "null") + ",\"contextScalars\":" + (source_head ? std::to_string(context_scalars) : "null")
                + ",\"sourceColumn\":" + (state.editor ? std::to_string(gtk_adjustment_get_value(editor_source_columns(state.editor))) : "null")
                + ",\"captureWaitUs\":" + std::to_string(capture_wait) + ",\"captureAttempts\":" + std::to_string(capture_attempts)
                + ",\"width\":" + std::to_string(gtk_widget_get_width(GTK_WIDGET(state.window)))
                + ",\"visibleNativeUtf16\":" + std::to_string(offset(visible_native))
                + ",\"caretBufferRect\":" + rectangle_json(caret_rect)
                + ",\"characterBufferRect\":" + rectangle_json(character_buffer)
                + ",\"characterWindowRect\":" + rectangle_json(character_window)
                + ",\"characterVisible\":" + (character_visible ? "true" : "false")
                + ",\"visibleBufferRect\":" + rectangle_json(visible)
                + ",\"horizontalValue\":" + std::to_string(gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(state.view))))
                + ",\"horizontalUpper\":" + std::to_string(gtk_adjustment_get_upper(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(state.view))))
                + ",\"horizontalPage\":" + std::to_string(gtk_adjustment_get_page_size(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(state.view))))
                + ",\"anchor\":" + std::to_string(selection.anchor) + ",\"caret\":" + std::to_string(selection.caret)
                + ",\"control\":" + ime_json(std::to_string(reinterpret_cast<std::uintptr_t>(state.view))) + ",\"focused\":" + (gtk_widget_has_focus(GTK_WIDGET(state.view)) ? "true" : "false")
                + ",\"visualRows\":" + std::to_string(rows) + ",\"logicalRows\":" + std::to_string(gtk_text_buffer_get_line_count(state.buffer))
                + ",\"roomState\":" + room + ",\"peerSelection\":" + peer
                + ",\"events\":" + array(state.events) + ",\"keys\":" + array(state.keys) + ",\"insertions\":" + array(state.insertions) + '}';
            require(g_file_set_contents_full((state.directory / ("state-" + std::to_string(serial) + ".json")).c_str(), json.data(), json.size(), G_FILE_SET_CONTENTS_CONSISTENT, 0600, nullptr), "Could not save GTK IME state");
        } catch (const std::exception& error) { state.error = error.what(); g_main_loop_quit(state.loop); }
        return G_SOURCE_CONTINUE;
    }, &state);
    g_main_loop_run(state.loop);
    g_source_remove(poll);
    gtk_window_destroy(window);
    g_main_loop_unref(state.loop);
    require(state.error.empty(), state.error.c_str());
    return 0;
}
#else
int service_ime_client(const std::string&, const std::filesystem::path&, const char* = nullptr, uint32_t = 0) {
    throw std::runtime_error("The service IME witness requires the GTK X11 backend");
}
#endif

#ifdef HICK_EDITOR_GTK_COLLABORATION
void check_selection_island(GtkWindow* window) {
    const std::string source = "one café 🐝\r\nlast\r\n";
    using Replica = std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)>;
    using Snap = std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)>;
    using Packet = std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)>;
    for (uint32_t trial = 0; trial < 8; ++trial) {
        const Replica peer(hick_editor_replica_open(9000 + trial * 2), hick_editor_replica_close);
        const auto edit = [&](size_t first, size_t last, std::string_view text) {
            const Snap base(hick_editor_replica_snapshot(peer.get()), hick_editor_release);
            const Packet packet(hick_editor_replica_replace(peer.get(), base.get(), first, last,
                reinterpret_cast<const uint8_t*>(text.data()), text.size()), hick_editor_blob_close);
            require(bool(packet), "Could not author selected-island peer update");
        };
        edit(0, 0, source);
        auto* editor = mount_widget(window, create_collaborative_editor(9001 + trial * 2));
        const Packet seed(hick_editor_replica_diff(peer.get(), nullptr, 0), hick_editor_blob_close);
        require(seed && editor_apply_update(editor, {hick_editor_blob_data(seed.get()), hick_editor_blob_len(seed.get())}) == ReplicaUpdate::Applied,
                "Could not seed selected-island editor");
        auto* buffer = native(editor);
        finish_native_gesture(editor);
        GtkTextIter first, last, middle;
        gtk_text_buffer_get_iter_at_offset(buffer, &first, 4);
        gtk_text_buffer_get_iter_at_offset(buffer, &last, 8);
        gtk_text_buffer_select_range(buffer, &last, &first);
        gtk_text_buffer_get_iter_at_offset(buffer, &middle, 6);
        auto* mark = gtk_text_buffer_create_mark(buffer, nullptr, &middle, TRUE);
        settle_viewport();
        struct Observation { GtkTextMark* mark; bool deleted = false; } observation{mark};
        const auto handler = g_signal_connect(buffer, "delete-range", G_CALLBACK(+[](GtkTextBuffer* buffer, GtkTextIter* first, GtkTextIter* last, gpointer data) {
            auto& observation = *static_cast<Observation*>(data);
            GtkTextIter at;
            gtk_text_buffer_get_iter_at_mark(buffer, &at, observation.mark);
            if (gtk_text_iter_compare(first, &at) <= 0 && gtk_text_iter_compare(&at, last) < 0) observation.deleted = true;
        }), &observation);
        const auto vector = editor_state_vector(editor).value();
        edit(0, 0, "Peer ");
        const Snap with_prefix(hick_editor_replica_snapshot(peer.get()), hick_editor_release);
        const auto end = hick_editor_utf16_length(with_prefix.get()) - 2;
        edit(end, end, "!");
        const Packet both(hick_editor_replica_diff(peer.get(), vector.data(), vector.size()), hick_editor_blob_close);
        require(both && editor_apply_update(editor, {hick_editor_blob_data(both.get()), hick_editor_blob_len(both.get())}) == ReplicaUpdate::Applied,
                "Could not deliver both peer edits in one packet");
        settle_viewport();
        check_text(editor, "Peer one café 🐝\r\nlast!\r\n");
        const auto selected = editor_source_selection(editor);
        require(selected && selected->anchor == 9 && selected->caret == 13,
                "Disjoint peer edits collapsed the unchanged selected source");
        gtk_text_buffer_get_iter_at_mark(buffer, &middle, mark);
        require(!observation.deleted && gtk_text_iter_get_offset(&middle) == 11,
                "A disjoint native patch deleted or displaced the selected interior");
        g_signal_emit_by_name(editor_text_view(editor), "copy-clipboard");
        require(clipboard_text(editor) == "café", "Disjoint peer edits changed selected-source Copy");
        g_signal_handler_disconnect(buffer, handler);
        gtk_text_buffer_delete_mark(buffer, mark);
    }
    std::cout << "GTK preserved selected native interiors, PRIMARY, reading marks and Copy across eight disjoint peer packets\n";
}
#endif

// A distant marker must be at the painted reading edge, not merely somewhere
// in a newly mounted slice. Keep the directed source selection while panning.
void check_horizontal_source(GtkWindow *window, const std::filesystem::path &directory) {
    const std::string head(40000, 'a'), body(55000, 'b');
    const std::string source = head + "😀middle " + body + "GTK tail\r\nShort row\r\n";
    auto *editor = mount(window, source);
    auto *view = editor_text_view(editor);
    auto *columns = editor_source_columns(editor);
    auto *buffer = native(editor);
    require(editor_reveal(editor, 0), "Could not reveal horizontal source start");
    settle_viewport();
    require(gtk_adjustment_get_upper(columns) > 95000 && gtk_adjustment_get_page_size(columns) > 1,
        "The horizontal adjustment does not cover the source row");
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_offset(buffer, &anchor, 9);
    gtk_text_buffer_get_iter_at_offset(buffer, &caret, 3);
    gtk_text_buffer_select_range(buffer, &caret, &anchor);
    const auto selected = editor_source_selection(editor);
    for (const auto column : {40000.0, gtk_adjustment_get_upper(columns) - gtk_adjustment_get_page_size(columns), 0.0}) {
        gtk_adjustment_set_value(columns, column);
        settle_viewport();
        const auto after = editor_source_selection(editor);
        require(selected && after && selected->anchor == after->anchor && selected->caret == after->caret,
            "Global GTK pan lost its directed source selection");
        require(gtk_text_buffer_get_char_count(buffer) <= 1024, "Global GTK pan mounted excessive native text");
        GtkTextIter first, last; gtk_text_buffer_get_bounds(buffer, &first, &last);
        const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
        require(std::string_view(text.get()).find(column == 40000 ? "😀middle" : column == 0 ? "aaaa" : "GTK tail") != std::string_view::npos,
            "Global GTK pan did not mount the requested distant source");
        if (column == 40000) {
            GdkRectangle visible; GtkTextIter first;
            gtk_text_view_get_visible_rect(view, &visible);
            gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
            require(gtk_text_iter_get_char(&first) == 0x1f600, "Global GTK pan did not put the requested glyph at the reading edge");
            gtk_window_set_default_size(window, 560, 360); settle_viewport();
            gtk_text_view_get_visible_rect(view, &visible);
            gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
            require(gtk_text_iter_get_char(&first) == 0x1f600, "Resize displaced the horizontal reading glyph");
        }
        check_text(editor, source);
        capture_text_view(window, view, directory / (column == 40000 ? "middle.png" : column == 0 ? "head.png" : "tail.png"));
        capture_widget(window, editor, directory / (column == 40000 ? "middle-widget.png" : column == 0 ? "head-widget.png" : "tail-widget.png"));
    }
    gtk_adjustment_set_value(columns, 40001); settle_viewport();
    require(gtk_adjustment_get_value(columns) == 40000, "Global pan retained a split-surrogate source column");
    check_text(editor, source);
    require(editor_reveal(editor, 40002), "Could not reveal the source immediately after emoji");
    settle_viewport();
    g_signal_emit_by_name(view, "insert-at-cursor", "x");
    check_text(editor, head + "😀xmiddle " + body + "GTK tail\r\nShort row\r\n");
    gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
    settle_viewport();
    check_text(editor, source);
    require(editor_source_selection(editor)->caret == 40002, "Horizontal source Undo lost its caret");
    gtk_adjustment_set_value(columns, 40000);
    settle_viewport();
    editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR);
    settle_viewport();
    require(gtk_adjustment_get_upper(columns) == 0, "Wrapped GTK source retained its global horizontal rail");
    editor_set_native_wrap(editor, GTK_WRAP_NONE);
    settle_viewport();
    require(gtk_adjustment_get_upper(columns) > 95000, "Unwrapping did not restore global source columns");
    g_printerr("GTK wrap-return source column %.17g\n", gtk_adjustment_get_value(columns));
    capture_text_view(window, view, directory / "wrap-return.png");
    require(gtk_adjustment_get_value(columns) > 39800 && gtk_adjustment_get_value(columns) <= 40000,
        "Wrap switching lost the horizontal source reading region");
    gtk_text_view_set_editable(view, FALSE);
    gtk_adjustment_set_value(columns, 40000); settle_viewport();
    require(!gtk_text_view_get_editable(view), "Panning changed native readonly permission");
    require(editor_reveal(editor, hick_editor_utf16_length(editor_snapshot(editor)) - 2), "Could not reveal the following short row");
    settle_viewport();
    require(gtk_adjustment_get_upper(columns) == 0 && gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view))) == 0,
        "Leaving an oversized row retained its horizontal source range or pixel offset");
    check_text(editor, source);
#ifdef HICK_EDITOR_GTK_COLLABORATION
    using Replica = std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)>;
    using Snap = std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)>;
    using Packet = std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)>;
    const Replica peer(hick_editor_replica_open(99002), hick_editor_replica_close);
    const auto edit = [&](std::string_view text) {
        const Snap base(hick_editor_replica_snapshot(peer.get()), hick_editor_release);
        Packet update(hick_editor_replica_replace(peer.get(), base.get(), 0, 0,
            reinterpret_cast<const uint8_t *>(text.data()), text.size()), hick_editor_blob_close);
        require(bool(update), "Could not author horizontal-source peer edit");
        return update;
    };
    const auto seed = edit(source);
    auto *replica = mount_widget(window, create_collaborative_editor(99001));
    require(editor_apply_update(replica, {hick_editor_blob_data(seed.get()), hick_editor_blob_len(seed.get())}) == ReplicaUpdate::Applied,
        "Could not seed the horizontal source replica");
    require(editor_reveal(replica, 0), "Could not reveal the replica source head");
    settle_viewport();
    auto *replica_columns = editor_source_columns(replica);
    gtk_adjustment_set_value(replica_columns, 40000); settle_viewport();
    const auto prefix = edit("Peer ");
    require(editor_apply_update(replica, {hick_editor_blob_data(prefix.get()), hick_editor_blob_len(prefix.get())}) == ReplicaUpdate::Applied,
        "Could not apply a peer prefix while horizontally panned");
    settle_viewport();
    check_text(replica, "Peer " + source);
    require(gtk_adjustment_get_value(replica_columns) == 40005, "Peer prefix displaced the anchored horizontal reading position");
    GdkRectangle visible; GtkTextIter first;
    gtk_text_view_get_visible_rect(editor_text_view(replica), &visible);
    gtk_text_view_get_iter_at_location(editor_text_view(replica), &first, visible.x, visible.y);
    require(gtk_text_iter_get_char(&first) == 0x1f600, "Peer prefix displaced the painted horizontal reading glyph");
    capture_text_view(window, editor_text_view(replica), directory / "peer-prefix.png");
#endif
    std::string rtl;
    for (int repeat = 0; repeat < 20000; ++repeat) rtl += "אבג ";
    auto *rtl_editor = mount(window, rtl);
    require(editor_reveal(rtl_editor, 0), "Could not reveal the RTL source head");
    settle_viewport();
    auto *rtl_pixels = gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(editor_text_view(rtl_editor)));
    const auto before_rtl = gtk_adjustment_get_value(rtl_pixels);
    require(before_rtl > 100, "The RTL source head was not on the visual right");
    GtkTextIter rtl_head; gtk_text_buffer_get_start_iter(native(rtl_editor), &rtl_head);
    GdkRectangle rtl_glyph; gtk_text_view_get_iter_location(editor_text_view(rtl_editor), &rtl_head, &rtl_glyph);
    g_printerr("RTL head x=%d widget=%d page=%.17g before=%.17g\n", rtl_glyph.x, gtk_widget_get_width(GTK_WIDGET(editor_text_view(rtl_editor))), gtk_adjustment_get_page_size(rtl_pixels), before_rtl);
    gtk_adjustment_set_value(rtl_pixels, before_rtl - 60); settle_viewport();
    g_printerr("RTL after=%.17g source=%.17g\n", gtk_adjustment_get_value(rtl_pixels), gtk_adjustment_get_value(editor_source_columns(rtl_editor)));
    capture_widget(window, rtl_editor, directory / "rtl-native-pan.png");
    require(gtk_adjustment_get_value(rtl_pixels) < before_rtl,
        "Source-head reconciliation prevented native RTL scrolling");
    check_text(rtl_editor, rtl);
    capture_widget(window, rtl_editor, directory / "rtl-native-pan.png");
    std::cout << "GTK global horizontal source traversal retained Unicode, directed selection, source history and wrap policy\n";
}

void check_accessible_language_cancel(GtkWindow *window, const std::filesystem::path &input,
    const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0)
    require(std::filesystem::create_directory(directory), "Supply a new language-cancel directory");
    std::ifstream file(input, std::ios::binary); require(bool(file), "Could not read language-cancel input");
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    require(source.size() >= 1000000 && source.starts_with("café "), "Language-cancel replay needs the oversized Unicode fixture");
    std::string expected; expected.reserve(source.size());
    for (size_t at = 0; at < source.size(); ++at) {
        if (source[at] == '\r' && at + 1 < source.size() && source[at + 1] == '\n') { expected += '\n'; ++at; }
        else if (source[at] == '\r') expected += "␍";
        else if (!source[at]) expected += "␀";
        else expected += source[at];
    }
    using Bytes = std::unique_ptr<GBytes, decltype(&g_bytes_unref)>;
    const auto text_of = [](GBytes *bytes) {
        gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes, &count));
        if (count && !data[count - 1]) --count;
        return std::string(data, count);
    };
    size_t prefix = 256;
    while ((static_cast<unsigned char>(source[prefix]) & 0xc0) == 0x80) --prefix;
    auto *stock = mount_stock_view(window, source.substr(0, prefix), GTK_WRAP_NONE);
    const auto stock_language = std::string(pango_language_to_string(pango_context_get_language(gtk_text_view_get_ltr_context(stock))));
    auto *stock_api = GTK_ACCESSIBLE_TEXT_GET_IFACE(GTK_ACCESSIBLE_TEXT(stock));
    unsigned stock_first = 0, stock_last = 0;
    const Bytes oracle(stock_api->get_contents_at(GTK_ACCESSIBLE_TEXT(stock), 0, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD,
        &stock_first, &stock_last), g_bytes_unref);
    require(bool(oracle), "Stock prefix WORD oracle is unavailable");
    const auto stock_word = text_of(oracle.get());
    auto *editor = mount(window, source); auto *view = editor_text_view(editor);
    editor_set_native_wrap(editor, GTK_WRAP_NONE); await_document_coordinates(editor);
    const auto revision = editor_capture_source(editor);
    const auto selection = editor_source_selection(editor).value();
    const auto x = gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)));
    const auto y = gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view)));
    auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
    auto *context = gtk_text_view_get_ltr_context(view); auto *original = pango_context_get_language(context);
    const std::string language = pango_language_to_string(original);
    require(language == stock_language, "Stock and embedded language contexts differ");
    const auto exact_text = [&] {
        const Bytes bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        if (!bytes) return false;
        gsize count = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes.get(), &count));
        return std::string_view(data, count) == expected;
    };
    const auto text_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (!exact_text() && g_get_monotonic_time() < text_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(exact_text(), "Committed text did not become readable before language replay");
    { std::ofstream ready(directory / "ready.json"); ready << "{\"inputBytes\":" << source.size() << "}\n"; }
    const auto request_until = g_get_monotonic_time() + 15 * G_TIME_SPAN_SECOND;
    while (!std::filesystem::exists(directory / "language-request") && g_get_monotonic_time() < request_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(std::filesystem::exists(directory / "language-request"), "No external language request during Pango");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "before.png");
    const char *alternate = language == "fr" ? "ja" : "fr";
    const auto changed = g_get_monotonic_time();
    pango_context_set_language(context, pango_language_from_string(alternate));
    const Bytes stale(api->get_contents_at(accessible, 0, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, nullptr, nullptr), g_bytes_unref);
    require(!stale && exact_text(), "Temporary language exposed old boundaries or hid readable text");
    pango_context_set_language(context, original);
    const Bytes resumed(api->get_contents_at(accessible, 0, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, nullptr, nullptr), g_bytes_unref);
    const auto reverted = g_get_monotonic_time();
    require(!resumed && exact_text(), "Unfinished original boundaries became available during round trip");
    g_printerr("LANGUAGE_CANCEL changed_us=%" G_GINT64_FORMAT " reverted_us=%" G_GINT64_FORMAT "\n", changed, reverted);
    unsigned first = 0, last = 0;
    Bytes word(nullptr, g_bytes_unref);
    const auto ready_until = g_get_monotonic_time() + 30 * G_TIME_SPAN_SECOND;
    bool ready = false;
    do {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
        word.reset(api->get_contents_at(accessible, 0, GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD, &first, &last));
        auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
        ready = word && failure == nullptr; g_free(failure);
    } while (!ready && g_get_monotonic_time() < ready_until);
    require(ready && first == stock_first && last == stock_last && text_of(word.get()) == stock_word,
        "Current language WORD differs from stock after cancellation");
    check_text(editor, source);
    const auto after = editor_source_selection(editor).value();
    require(hick_editor_snapshot_matches(revision.get(), editor_snapshot(editor)) && selection.anchor == after.anchor
        && selection.caret == after.caret, "Language cancellation changed source revision or selection");
    require(x == gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)))
        && y == gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view))), "Language cancellation moved reading position");
    capture_ready_frame(window, GTK_WIDGET(view), directory / "after.png");
    const auto released_until = g_get_monotonic_time() + 10 * G_TIME_SPAN_SECOND;
    while (!std::filesystem::exists(directory / "release-observed") && g_get_monotonic_time() < released_until) {
        while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
    }
    require(std::filesystem::exists(directory / "release-observed"), "No audited language-task release");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    g_key_file_set_uint64(receipt.get(), "input", "bytes", source.size());
    char *hash = g_compute_checksum_for_data(G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(source.data()), source.size());
    g_key_file_set_string(receipt.get(), "input", "sha256", hash); g_free(hash);
    g_key_file_set_string(receipt.get(), "language", "original", language.c_str());
    g_key_file_set_string(receipt.get(), "language", "temporary", alternate);
    g_key_file_set_int64(receipt.get(), "run", "changedUs", changed);
    g_key_file_set_int64(receipt.get(), "run", "revertedUs", reverted);
    g_key_file_set_uint64(receipt.get(), "word", "start", first); g_key_file_set_uint64(receipt.get(), "word", "end", last);
    g_key_file_set_string(receipt.get(), "word", "text", stock_word.c_str());
    g_key_file_set_boolean(receipt.get(), "result", "stockWordAndUnchangedSourceSelectionReading", TRUE);
    require(g_key_file_save_to_file(receipt.get(), (directory / "language.ini").c_str(), nullptr), "Could not save language-cancel result");
#else
    throw std::runtime_error("Language cancellation replay needs GTK 4.22");
#endif
}

void benchmark_gtk(const char *input, const char *output, bool wheel_replay = false) {
    const auto directory = std::filesystem::path(output);
    require(std::filesystem::create_directory(directory), "Supply a new GTK benchmark directory");
    const auto now = [] { return g_get_monotonic_time(); };
    const auto read_start = now();
    std::ifstream file(input, std::ios::binary);
    require(bool(file), "Could not read the GTK benchmark input");
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    require(!source.empty(), "GTK benchmark input is empty");
    const auto read_ms = (now() - read_start) / 1000.0;
    const auto rss = [](const char *key) -> gint64 {
        std::ifstream status("/proc/self/status");
        std::string line;
        while (std::getline(status, line))
            if (line.starts_with(key)) return std::stoll(line.substr(std::string(key).size()));
        return -1;
    };
    require(gtk_init_check(), "GTK could not open a display");
    g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
    auto *window = GTK_WINDOW(gtk_window_new());
    gtk_window_set_default_size(window, 800, 500);
    const auto baseline = rss("VmRSS:");
    const auto frame = [&](GtkWidget *editor) {
        auto *clock = gtk_widget_get_frame_clock(editor);
        require(clock, "GTK benchmark has no frame clock");
        const auto deadline = now() + 5 * G_TIME_SPAN_SECOND;
        do {
            bool painted = false;
            const auto handler = g_signal_connect(clock, "after-paint", G_CALLBACK(+[](GdkFrameClock *, gpointer data) {
                *static_cast<bool *>(data) = true;
            }), &painted);
            gtk_widget_queue_draw(editor);
            gdk_frame_clock_request_phase(clock, GDK_FRAME_CLOCK_PHASE_AFTER_PAINT);
            while (!painted && now() < deadline) {
                while (g_main_context_iteration(nullptr, FALSE)) {}
                if (!painted) g_usleep(1000);
            }
            g_signal_handler_disconnect(clock, handler);
            require(painted, "GTK benchmark frame did not finish");
            // A source-window rebase can invalidate the cached subtree after
            // after-paint. Include the next valid frame in this same sample.
            if (!capture_widget(window, GTK_WIDGET(editor_text_view(editor)), {}, true).empty()) return;
        } while (now() < deadline);
        require(false, "GTK benchmark never produced a current native viewport snapshot");
    };
    std::vector<double> open, seek, typing, typing_dispatch, scroll, resize;
    size_t typing_retained_revision = 0;
    const auto measure = [&](std::vector<double> &samples, auto action, GtkWidget *editor) {
        const auto start = now();
        action();
        frame(editor);
        samples.push_back((now() - start) / 1000.0);
    };
    std::cerr << "benchmark open\n";
    const auto open_start = now();
    auto *editor = mount(window, source);
    frame(editor);
    open.push_back((now() - open_start) / 1000.0);
    const auto mounted = rss("VmRSS:");
    const auto length = hick_editor_utf16_length(editor_snapshot(editor));
    const auto lines = hick_editor_line_count(editor_snapshot(editor));
    auto *view = editor_text_view(editor);
    const auto reading_mark = [&] {
        GdkRectangle visible, glyph; GtkTextIter first;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
        gtk_text_view_get_iter_location(view, &first, &glyph);
        const auto source_offset = editor_source_offset(editor, gtk_text_iter_get_offset(&first));
        require(bool(source_offset), "GTK benchmark could not map its native reading glyph");
        return std::pair{*source_offset, std::pair{visible.x - glyph.x, visible.y - glyph.y}};
    };
    for (int sample = 0; sample < 20; ++sample) {
        std::cerr << "benchmark seek " << sample << "\n";
        measure(seek, [&] { require(editor_reveal(editor, sample % 2 ? length : 0), "GTK seek failed"); }, editor);
        require(editor_reveal(editor, length), "GTK tail preparation failed");
        frame(editor);
        std::cerr << "benchmark typing " << sample << "\n";
        const auto before_typing = editor_capture_source(editor);
        require(bool(before_typing), "Could not retain typing baseline");
        measure(typing, [&] {
            const auto dispatch_start = now();
            gtk_text_buffer_begin_user_action(native(editor));
            g_signal_emit_by_name(view, "insert-at-cursor", "x");
            if (hick_editor_snapshot_matches(before_typing.get(), editor_snapshot(editor))) ++typing_retained_revision;
            gtk_text_buffer_end_user_action(native(editor));
            typing_dispatch.push_back((now() - dispatch_start) / 1000.0);
        }, editor);
        check_text(editor, source + "x");
        const auto typed_selection = editor_source_selection(editor);
        require(typed_selection && typed_selection->anchor == length + 1 && typed_selection->caret == length + 1,
                "GTK benchmark typing lost its source selection");
        gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr);
        frame(editor);
        check_text(editor, source);
        const auto undone_selection = editor_source_selection(editor);
        require(undone_selection && undone_selection->anchor == length && undone_selection->caret == length,
                "GTK benchmark Undo lost its source selection");
        require(editor_reveal(editor, length), "GTK scroll preparation failed");
        frame(editor);
        auto *adjustment = lines > 1 ? editor_source_rows(editor)
            : gtk_adjustment_get_upper(editor_source_columns(editor)) > 0 ? editor_source_columns(editor)
                : gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
        require(gtk_adjustment_get_value(adjustment) > 0, "GTK scroll measurement would be a no-op");
        std::cerr << "benchmark scroll " << sample << "\n";
        measure(scroll, [&] { gtk_adjustment_set_value(adjustment, 0); }, editor);
        require(gtk_adjustment_get_value(adjustment) == 0, "GTK scroll adjustment failed");
        std::cerr << "benchmark resize " << sample << "\n";
        const auto before_resize = editor_source_selection(editor);
        require(bool(before_resize), "GTK benchmark has no resize source selection");
        const auto before_reading = reading_mark();
        measure(resize, [&] {
            const auto width = sample % 2 ? 800 : 560, height = sample % 2 ? 500 : 360;
            gtk_window_set_default_size(window, width, height);
            const auto deadline = now() + 5 * G_TIME_SPAN_SECOND;
            while ((gtk_widget_get_width(editor) != width || gtk_widget_get_height(editor) != height) && now() < deadline) {
                while (g_main_context_iteration(nullptr, FALSE)) {}
                g_usleep(1000);
            }
            require(gtk_widget_get_width(editor) == width && gtk_widget_get_height(editor) == height,
                    "GTK benchmark resize allocation timed out");
        }, editor);
        check_text(editor, source);
        require(gtk_widget_get_width(editor) == (sample % 2 ? 800 : 560)
                && gtk_widget_get_height(editor) == (sample % 2 ? 500 : 360), "GTK benchmark resize did not change allocation");
        const auto after_resize = editor_source_selection(editor);
        require(after_resize && after_resize->anchor == before_resize->anchor && after_resize->caret == before_resize->caret,
                "GTK benchmark resize changed source selection");
        require(gtk_adjustment_get_value(adjustment) == 0, "GTK benchmark resize displaced its source reading origin");
        require(reading_mark() == before_reading, "GTK benchmark resize displaced its native reading glyph or pixel inset");
        require(gtk_text_buffer_get_char_count(native(editor)) <= 32768, "GTK benchmark exceeded its native text bound");
    }
    std::vector<double> wheel_forward, wheel_reverse;
    int wheel_events = 0, wheel_clamped = 0, wheel_max_native = 0;
    double wheel_origin = 0, wheel_reached = 0, wheel_returned = 0;
    if (wheel_replay) {
#ifdef GDK_WINDOWING_X11
        require(GDK_IS_X11_DISPLAY(gdk_display_get_default()), "Wheel replay requires an X11 display");
        std::cerr << "benchmark wheel prepare\n";
        require(editor_reveal(editor, 0), "Could not reveal the wheel source origin");
        frame(editor);
        auto *adjustment = lines > 1 ? editor_source_rows(editor)
            : gtk_adjustment_get_upper(editor_source_columns(editor)) > 0 ? editor_source_columns(editor)
                : gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view));
        wheel_origin = gtk_adjustment_get_value(adjustment);
        const auto selection = editor_source_selection(editor);
        require(selection.has_value(), "Wheel replay has no source selection");
        auto *observer = gtk_event_controller_legacy_new();
        gtk_event_controller_set_propagation_phase(observer, GTK_PHASE_CAPTURE);
        g_signal_connect(observer, "event", G_CALLBACK(+[](GtkEventControllerLegacy *, GdkEvent *event, gpointer data) -> gboolean {
            if (gdk_event_get_event_type(event) == GDK_SCROLL) ++*static_cast<int *>(data);
            return FALSE;
        }), &wheel_events);
        gtk_widget_add_controller(editor, observer);
        const auto dispatch = [](std::vector<std::string> arguments) {
            std::vector<char *> argv;
            for (auto &argument : arguments) argv.push_back(argument.data());
            argv.push_back(nullptr);
            gint status = -1;
            require(g_spawn_sync(nullptr, argv.data(), nullptr, G_SPAWN_SEARCH_PATH, nullptr, nullptr,
                nullptr, nullptr, &status, nullptr) && g_spawn_check_wait_status(status, nullptr), "Native wheel input dispatch failed");
        };
        const auto xid = gdk_x11_surface_get_xid(gtk_native_get_surface(GTK_NATIVE(window)));
        dispatch({"xdotool", "windowraise", std::to_string(xid), "windowfocus", std::to_string(xid),
            "mousemove", "--sync", "--window", std::to_string(xid), "20", "20"});
        for (const auto direction : {-1, 1}) {
            for (int tick = 0; tick < 128; ++tick) {
                const auto before = gtk_adjustment_get_value(adjustment);
                const auto events_before = wheel_events;
                const auto button = lines > 1 ? (direction < 0 ? "5" : "4") : (direction < 0 ? "7" : "6");
                measure(direction < 0 ? wheel_forward : wheel_reverse, [&] {
                    dispatch({"xdotool", "mousedown", button, "mouseup", button});
                }, editor);
                require(wheel_events > events_before, "GTK did not observe a real wheel event");
                const auto after = gtk_adjustment_get_value(adjustment);
                const bool clamped = direction > 0 && before == gtk_adjustment_get_lower(adjustment) && after == before;
                if (clamped) ++wheel_clamped;
                require(direction < 0 ? after > before : after < before || clamped, "Native wheel stalled or reversed away from its boundary");
                const auto selected = editor_source_selection(editor);
                require(selected && selected->anchor == selection->anchor && selected->caret == selection->caret,
                    "Native wheel moved the source selection");
                wheel_max_native = std::max(wheel_max_native, gtk_text_buffer_get_char_count(native(editor)));
                require(wheel_max_native <= 32768, "Native wheel exceeded the bounded text slice");
            }
            if (direction < 0) {
                wheel_reached = gtk_adjustment_get_value(adjustment);
                capture_text_view(window, view, directory / "wheel-forward.png");
            }
            check_text(editor, source);
        }
        wheel_returned = gtk_adjustment_get_value(adjustment);
        if (wheel_returned != wheel_origin)
            g_printerr("Wheel origin %.17g returned %.17g difference %.17g\n", wheel_origin, wheel_returned, wheel_returned - wheel_origin);
        capture_text_view(window, view, directory / "wheel-returned.png");
        require(lines > 1 || adjustment == editor_source_columns(editor) ? wheel_returned == wheel_origin : std::abs(wheel_returned - wheel_origin) < 0.000001,
            "Wheel replay did not return to its reading origin");
        gtk_widget_remove_controller(editor, observer);
#else
        require(false, "Wheel replay requires the GTK X11 backend");
#endif
    }
    capture_text_view(window, view, directory / "viewport.png");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    const auto integer = [&](const char *key, gint64 value) { g_key_file_set_int64(receipt.get(), "run", key, value); };
    g_key_file_set_string(receipt.get(), "run", "source", input);
    g_key_file_set_string(receipt.get(), "run", "display", G_OBJECT_TYPE_NAME(gdk_display_get_default()));
    g_key_file_set_string(receipt.get(), "run", "timing", "next GTK after-paint plus offscreen viewport capture");
    g_key_file_set_string(receipt.get(), "run", "wrap", "off");
    g_key_file_set_string(receipt.get(), "run", "typingAction", "explicit outer GTK user action: begin, insert-at-cursor, end");
    g_key_file_set_string(receipt.get(), "run", "typingDispatchTiming", "synchronous action and source commit only; excludes after-paint and capture; not physical key latency");
    integer("typingRetainedOriginalRevision", typing_retained_revision);
    integer("typingUndoSelectionChecks", typing.size());
    integer("resizeSelectionReadingChecks", resize.size());
    g_key_file_set_string(receipt.get(), "run", "scrollAxis", lines > 1 ? "source-rows" : gtk_adjustment_get_upper(editor_source_columns(editor)) > 0 ? "source-columns" : "native-slice-horizontal");
    g_key_file_set_double(receipt.get(), "run", "fileReadMs", read_ms);
    integer("sourceBytes", source.size()); integer("sourceUtf16", length);
    integer("gtkMajor", gtk_get_major_version()); integer("gtkMinor", gtk_get_minor_version()); integer("gtkMicro", gtk_get_micro_version());
    integer("baselineRssKiB", baseline); integer("mountedRssKiB", mounted);
    integer("finalRssKiB", rss("VmRSS:")); integer("processPeakRssKiB", rss("VmHWM:"));
    integer("nativeScalars", gtk_text_buffer_get_char_count(native(editor)));
    const auto record = [&](const char *name, std::vector<double> values) {
        g_key_file_set_double_list(receipt.get(), name, "samplesMs", values.data(), values.size());
        std::sort(values.begin(), values.end());
        g_key_file_set_double(receipt.get(), name, "p50Ms", values[(values.size() - 1) / 2]);
        g_key_file_set_double(receipt.get(), name, "p95Ms", values[(values.size() * 95 + 99) / 100 - 1]);
        g_key_file_set_double(receipt.get(), name, "maxMs", values.back());
    };
    record("open", open); record("seek", seek); record("typing", typing); record("typingDispatch", typing_dispatch);
    record("scroll", scroll); record("resize", resize);
    if (wheel_replay) {
        record("wheelForward", wheel_forward); record("wheelReverse", wheel_reverse);
        integer("wheelEvents", wheel_events); integer("wheelEventsPerDirection", 128);
        integer("wheelClampedReverse", wheel_clamped); integer("wheelMaximumNativeScalars", wheel_max_native);
        g_key_file_set_double(receipt.get(), "run", "wheelOrigin", wheel_origin);
        g_key_file_set_double(receipt.get(), "run", "wheelForwardPosition", wheel_reached);
        g_key_file_set_double(receipt.get(), "run", "wheelReturnedPosition", wheel_returned);
        g_key_file_set_string(receipt.get(), "run", "wheelTiming", "xdotool dispatch through next GTK after-paint and offscreen capture");
    }
    require(g_key_file_save_to_file(receipt.get(), (directory / "benchmark.ini").c_str(), nullptr), "Could not save GTK benchmark observations");
    gtk_window_destroy(window);
}

#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
void record_native_process_memory(GKeyFile *receipt,const char *phase);
#endif

void measure_accessible_cache(GtkWindow *window, const std::filesystem::path &input,
    const std::filesystem::path &directory) {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
    require(std::filesystem::create_directory(directory), "Supply a new cache measurement directory");
    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> receipt(g_key_file_new(), g_key_file_unref);
    const auto persist = [&] {
        require(g_key_file_save_to_file(receipt.get(), (directory / "measure.ini").c_str(), nullptr),
            "Could not save accessible-cache measurements");
    };
    const auto memory = [&](const char *group) {
        record_native_process_memory(receipt.get(),group);
        persist();
    };
    memory("beforeInput");
    std::ifstream file(input, std::ios::binary); require(bool(file), "Could not read cache measurement input");
    const std::string source((std::istreambuf_iterator<char>(file)), {});
    require(!source.empty(), "Cache measurement input is empty");
    std::string expected; expected.reserve(source.size());
    for (size_t at = 0; at < source.size(); ++at) {
        if (source[at] == '\r' && at + 1 < source.size() && source[at + 1] == '\n') { expected += '\n'; ++at; }
        else if (source[at] == '\r') expected += "␍";
        else if (!source[at]) expected += "␀";
        else expected += source[at];
    }
    g_key_file_set_uint64(receipt.get(), "input", "bytes", source.size());
    char *hash = g_compute_checksum_for_data(G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(source.data()), source.size());
    g_key_file_set_string(receipt.get(), "input", "sha256", hash); g_free(hash);
    g_key_file_set_string(receipt.get(), "scope", "memory", "whole Linux probe; raw VmRSS/VmHWM and largest reported sample, not per-phase peak or net editor memory");
    g_key_file_set_string(receipt.get(), "scope", "action", "native insert-at-cursor and Undo API dispatch, not physical key latency");
    g_key_file_set_string(receipt.get(), "scope", "wrap", "off");
    memory("inputAndOracle");
    auto *editor = mount(window, source); auto *view = editor_text_view(editor);
    editor_set_native_wrap(editor, GTK_WRAP_NONE);
    auto *accessible = GTK_ACCESSIBLE_TEXT(view); auto *api = GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
    require(api->get_contents, "Native accessible text getter is unavailable");
    await_document_coordinates(editor);
    if (auto *activate = api->get_contents(accessible, 0, 0)) g_bytes_unref(activate);
    const auto await_ready = [&] {
        const auto deadline = g_get_monotonic_time() + 30 * G_TIME_SPAN_SECOND;
        bool ready = false;
        do {
            while (g_main_context_iteration(nullptr, FALSE)) {} g_usleep(1000);
            auto *failure = gtk_test_accessible_check_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, FALSE);
            ready = failure == nullptr; g_free(failure);
        } while (!ready && g_get_monotonic_time() < deadline);
        require(ready, "Accessible-cache work did not become ready");
    };
    await_ready();
    capture_ready_frame(window, GTK_WIDGET(view), directory / "ready.png");
    memory("initialReady");
    const auto selection = editor_source_selection(editor).value();
    const auto x = gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)));
    const auto y = gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view)));
    for (int sample = 0; sample < 3; ++sample) {
        const auto began = g_get_monotonic_time();
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        const auto elapsed = g_get_monotonic_time() - began;
        require(bool(bytes), "Admitted cache text is unavailable");
        gsize size = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes.get(), &size));
        require(std::string_view(data, size) == expected, "Admitted cache text differs from source");
        const auto group = "sample-" + std::to_string(sample);
        g_key_file_set_int64(receipt.get(), group.c_str(), "getterUs", elapsed);
        g_key_file_set_uint64(receipt.get(), group.c_str(), "returnedBytes", size);
        memory(group.c_str());
    }
    check_text(editor, source);
    const auto after = editor_source_selection(editor).value();
    require(after.anchor == selection.anchor && after.caret == selection.caret, "Cache reads moved source selection");
    require(x == gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)))
        && y == gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view))), "Cache reads moved reading position");
    g_key_file_set_boolean(receipt.get(), "result", "exactBytesAndReading", TRUE); persist();
    struct Pulse { gint64 last = 0, maximum = 0; size_t count = 0; } pulse;
    struct Timer { guint id; ~Timer() { g_source_remove(id); } } timer{
        g_timeout_add(5, +[](gpointer value) -> gboolean {
            auto &pulse = *static_cast<Pulse *>(value); const auto now = g_get_monotonic_time();
            pulse.maximum = std::max(pulse.maximum, now - pulse.last); pulse.last = now; ++pulse.count;
            return G_SOURCE_CONTINUE;
        }, &pulse)};
    require(editor_reveal(editor, 0), "Could not place cache prefix edit");
    for (bool undo : {false, true}) {
        const char *group = undo ? "undo" : "prefixEdit";
        pulse = {g_get_monotonic_time(), 0, 0};
        const auto began = g_get_monotonic_time();
        if (undo) require(gtk_widget_activate_action(GTK_WIDGET(view), "text.undo", nullptr), "Cache prefix Undo is unavailable");
        else g_signal_emit_by_name(view, "insert-at-cursor", "Z");
        const auto action = g_get_monotonic_time() - began;
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> cold(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        require(cold && g_bytes_get_size(cold.get()) == 0, "Cold getter exposed obsolete cached text");
        await_ready();
        const auto admitted = g_get_monotonic_time(); pulse.maximum = std::max(pulse.maximum, admitted - pulse.last);
        const auto getter = g_get_monotonic_time();
        const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> bytes(api->get_contents(accessible, 0, G_MAXUINT), g_bytes_unref);
        const auto elapsed = g_get_monotonic_time() - getter;
        require(bool(bytes), "Edited cache text is unavailable");
        gsize size = 0; const auto *data = static_cast<const char *>(g_bytes_get_data(bytes.get(), &size));
        require(undo ? std::string_view(data, size) == expected
            : size == expected.size() + 1 && data[0] == 'Z' && std::string_view(data + 1, size - 1) == expected,
            "Edited cache text differs from committed source");
        g_key_file_set_int64(receipt.get(), group, "nativeActionUs", action);
        g_key_file_set_int64(receipt.get(), group, "throughReadyUs", admitted - began);
        g_key_file_set_int64(receipt.get(), group, "getterUs", elapsed);
        g_key_file_set_int64(receipt.get(), group, "heartbeatMaxGapUs", pulse.maximum);
        g_key_file_set_uint64(receipt.get(), group, "heartbeatCount", pulse.count);
        memory(group);
        check_text(editor, undo ? source : "Z" + source);
    }
    capture_ready_frame(window, GTK_WIDGET(view), directory / "undone.png");
    g_key_file_set_boolean(receipt.get(), "result", "prefixEditUndoExact", TRUE); persist();
#else
    throw std::runtime_error("Accessible-cache memory measurement requires Linux GTK 4.22+");
#endif
}

void check_native_prefix_edits(GtkWidget *editor, GtkTextView *view, const std::string &source, const std::filesystem::path &directory) {
    auto *buffer=gtk_text_view_get_buffer(view);
    auto *tag=static_cast<GtkTextTag *>(g_object_get_data(G_OBJECT(view),"hickory-native-context-tag"));
    require(tag,"Prefix edit witness requires an actual context tag");
    const auto head=editor_source_offset(editor,0).value();
    int prefix=0;
    while(prefix<gtk_text_buffer_get_char_count(buffer) && editor_source_offset(editor,prefix+1)==std::optional<size_t>(head))++prefix;
    require(prefix>0,"Prefix edit witness did not find zero-source context");
    const auto require_tags=[&] {
        const auto count=gtk_text_buffer_get_char_count(buffer);
        for(int n=0;n<count;++n) {
            const auto here=editor_source_offset(editor,n),next=editor_source_offset(editor,n+1);
            require(here && next,"Prefix edit lost source mappings");
            if(*next>*here) { GtkTextIter at;gtk_text_buffer_get_iter_at_offset(buffer,&at,n);
                require(gtk_text_iter_editable(&at,TRUE),"Context made authored text noneditable");
                require(!gtk_text_iter_has_tag(&at,tag),"Hidden context tag escaped onto authored text"); }
        }
    };
    require_tags();
    GtkTextIter seam;gtk_text_buffer_get_iter_at_offset(buffer,&seam,prefix);gtk_text_buffer_place_cursor(buffer,&seam);
    HickEditorRange range;require(hick_editor_utf8_range(editor_snapshot(editor),head,head,&range)==HICK_EDITOR_OK,"Prefix seam byte conversion failed");const auto byte=range.start;
    auto inserted=source;inserted.insert(byte,"Z");
    g_signal_emit_by_name(view,"insert-at-cursor","Z");check_text(editor,inserted);require_tags();
    auto selected=editor_source_selection(editor).value();require(selected.anchor==head+1 && selected.caret==head+1,"Prefix typing lost source caret");
    g_signal_emit_by_name(view,"backspace");check_text(editor,source);require_tags();
    require(gtk_widget_activate_action(GTK_WIDGET(view),"text.undo",nullptr),"Could not Undo prefix backspace");check_text(editor,inserted);require_tags();
    require(gtk_widget_activate_action(GTK_WIDGET(view),"text.redo",nullptr),"Could not Redo prefix backspace");check_text(editor,source);require_tags();
    require(gtk_widget_activate_action(GTK_WIDGET(view),"text.undo",nullptr),"Could not restore prefix edit");check_text(editor,inserted);require_tags();
    require(gtk_widget_activate_action(GTK_WIDGET(view),"text.undo",nullptr),"Could not Undo prefix insertion");check_text(editor,source);require_tags();
    g_signal_emit_by_name(view,"select-all",TRUE);g_signal_emit_by_name(view,"backspace");check_text(editor,"");
    require(gtk_widget_activate_action(GTK_WIDGET(view),"text.undo",nullptr),"Could not Undo whole-source delete");check_text(editor,source);require_tags();
    std::ofstream edits(directory/"prefix-edits.ini");edits<<"[edits]\nzeroSourcePrefix="<<prefix<<"\nsourceHead="<<head<<"\ntyping=true\nbackspace=true\nundoRedo=true\nselectAllDeleteUndo=true\nauthoredTextUntagged=true\n";
    require(bool(edits),"Could not retain prefix edit receipt");
}
void check_wrapped_middle(GtkWindow *window, const std::filesystem::path &directory, bool prefix_edits=false,bool periodic=false) {
    require(std::filesystem::create_directory(directory), "Supply a new middle receipt directory");
    struct ProbeFont {
        GdkDisplay *display=nullptr;GtkCssProvider *provider=nullptr;
        ~ProbeFont() { if(provider) { gtk_style_context_remove_provider_for_display(display,GTK_STYLE_PROVIDER(provider));g_object_unref(provider); } }
    } font;
    const char *font_size=g_getenv("HICKORY_TEST_MIDDLE_FONT_SIZE");
    const char *late_density=g_getenv("HICKORY_TEST_HEAD_LATE_DENSITY");
    require(!late_density || std::string_view(late_density)=="font4" || std::string_view(late_density)=="height700","Unknown late head density scenario");
    if(font_size || late_density) {
        size_t parsed=0;const auto size=font_size ? std::stoi(font_size,&parsed) : 13;
        require((!font_size || parsed==std::strlen(font_size)) && size>=2 && size<=32,"Middle font size outside focused bounds");
        font.display=gdk_display_get_default();font.provider=gtk_css_provider_new();
        const auto css="textview { font-size: "+std::to_string(size)+"px; }";
        gtk_css_provider_load_from_data(font.provider,css.c_str(),-1);
        gtk_style_context_add_provider_for_display(font.display,GTK_STYLE_PROVIDER(font.provider),GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }
    const auto *context_profile=g_getenv("HICKORY_TEST_PERIODIC_CONTEXT");
    require(!context_profile || (periodic && (std::string_view(context_profile)=="ltr" || std::string_view(context_profile)=="ltr-bracket")),"Unknown periodic context profile");
    const std::string prefix=!context_profile ? "مرحبا A(" : std::string_view(context_profile)=="ltr-bracket" ? "hello a(" : "hello a ";
    const std::string suffix=!context_profile ? ") אב" : std::string_view(context_profile)=="ltr-bracket" ? ")end" : "done";
    const auto *glyph_profile=g_getenv("HICKORY_TEST_PERIODIC_GLYPHS");
    require(!glyph_profile || (periodic && (std::string_view(glyph_profile)=="han" || std::string_view(glyph_profile)=="latin")),"Unknown periodic glyph profile");
    const bool han=glyph_profile && std::string_view(glyph_profile)=="han";
    const bool latin=glyph_profile && std::string_view(glyph_profile)=="latin";
    require(!latin || context_profile,"Unbroken Latin fixture requires LTR context");
    const bool uniform=han || latin;const std::string repeated=han ? "中" : "v";const auto glyph_bytes=repeated.size();
    const auto *space_profile=g_getenv("HICKORY_TEST_PERIODIC_SPACE");
    require(!space_profile || (periodic && (std::string_view(space_profile)=="em" || std::string_view(space_profile)=="ideographic")),"Unknown periodic whitespace profile");
    const std::string gap=!space_profile ? " " : std::string_view(space_profile)=="em" ? "\u2003" : "\u3000";
    std::string unit;for(const char c:std::string_view("alpha beta gamma delta epsilon ")) {if(c==' ')unit+=gap;else unit+=c;}
    if(uniform) {require(!space_profile,"Uniform glyph fixture cannot substitute word spaces");unit.clear();for(int n=0;n<31;++n)unit+=repeated;}
    const auto *line_profile=g_getenv("HICKORY_TEST_PERIODIC_LINE");
    require(!line_profile || (periodic && (std::string_view(line_profile)=="shared" || std::string_view(line_profile)=="standalone")),"Unknown periodic LINE profile");
    const bool terminated=line_profile && std::string_view(line_profile)=="standalone";
    std::string source = prefix;
    for (int n = 0; n < (periodic ? 30000 : 6000); ++n) source += unit;
    source += periodic ? suffix : suffix+"\r\n";
    if(terminated)source+="\n";
    const char *input_path=g_getenv("HICKORY_TEST_MIDDLE_INPUT");
    if(input_path) {
        std::ifstream file(input_path,std::ios::binary);require(bool(file),"Could not read middle probe input");
        source.assign(std::istreambuf_iterator<char>(file),{});require(!source.empty(),"Middle probe input is empty");
    }
    auto *hash=g_compute_checksum_for_data(G_CHECKSUM_SHA256,reinterpret_cast<const guchar *>(source.data()),source.size());
    const std::string input_sha256(hash);g_free(hash);
    PointerText fixture(source);
    const char *percent_text = g_getenv("HICKORY_TEST_MIDDLE_PERCENT");
    const auto percent = percent_text ? std::stoi(percent_text) : 50;
    require(percent >= 0 && percent <= 90, "Middle percentage outside focused fixture bounds");
    auto target = fixture.native_source[(fixture.native_source.size()/100)*size_t(percent)];
    const char *align_text = g_getenv("HICKORY_TEST_MIDDLE_YALIGN");
    const double yalign = align_text ? std::stod(align_text) : 0.0;
    require(yalign >= 0.0 && yalign <= 1.0, "Middle alignment outside native bounds");
    std::string reference_source=prefix;for(int n=0;n<5424;++n)reference_source+=unit;reference_source+=suffix;
    size_t shift=periodic ? 380928 : 0,reference_row_step=62,reference_row_shift=6144,expected_native_rows=size_t(15001+terminated);
    std::optional<int> reference_margin;
    if(uniform) {
        std::string probe_source=prefix;for(int n=0;n<4096;++n)probe_source+=repeated;probe_source+=suffix;
        auto *probe=mount_stock_view(window,probe_source,GTK_WRAP_WORD_CHAR);settle_viewport();
        const std::unique_ptr<PangoLayout,decltype(&g_object_unref)> layout(pango_layout_new(gtk_text_view_get_ltr_context(probe)),g_object_unref);
        pango_layout_set_text(layout.get(),probe_source.data(),int(probe_source.size()));pango_layout_set_width(layout.get(),545*PANGO_SCALE);pango_layout_set_wrap(layout.get(),PANGO_WRAP_WORD_CHAR);
        const auto *line=pango_layout_get_line_readonly(layout.get(),1);const auto *next=pango_layout_get_line_readonly(layout.get(),2);
        require(line && next && line->length>0 && line->length==next->length && size_t(line->length)%glyph_bytes==0,"Uniform stock reference has no uniform interior rows");
        reference_row_step=size_t(line->length)/glyph_bytes;
        if(latin)target=(target/reference_row_step/1024)*1024*reference_row_step+1000;
        reference_row_shift=((target-(latin ? 512 : 16000))/reference_row_step/1024)*1024;require(reference_row_shift>0,"Uniform reference has no baseline-period displacement");
        shift=reference_row_shift*reference_row_step;const auto minimum=target-shift+4096;
        require(minimum<930000,"Uniform reference exceeds full fixture");
        const auto removed_rows=(930000-minimum)/reference_row_step;const auto reference_count=930000-removed_rows*reference_row_step;
        reference_source=prefix;for(size_t n=0;n<reference_count;++n)reference_source+=repeated;reference_source+=suffix;
        pango_layout_set_text(layout.get(),reference_source.data(),int(reference_source.size()));
        size_t reference_rows=0;PangoRectangle logical{};
        for(auto *node=pango_layout_get_lines_readonly(layout.get());node;node=node->next,++reference_rows) {
            const auto *row=static_cast<const PangoLayoutLine *>(node->data);
            if(reference_rows && node->next)require(row->length==int(reference_row_step*glyph_bytes),"Uniform reference lost its uniform interior period");
            if(reference_rows==1)pango_layout_line_get_extents(const_cast<PangoLayoutLine *>(row),nullptr,&logical);
        }
        require(reference_rows>2 && logical.height>0,"Uniform stock reference did not wrap");
        expected_native_rows=reference_rows+removed_rows+terminated;
        const auto margin=int64_t(reference_row_shift)*logical.height;
        require(margin%PANGO_SCALE==0 && margin/PANGO_SCALE<=G_MAXINT,"Uniform reference baseline displacement is invalid");reference_margin=int(margin/PANGO_SCALE);
    }
    PointerText reference(reference_source);
    std::string expected_periodic=prefix;for(int n=0;n<30000;++n)expected_periodic+=unit;expected_periodic+=suffix;if(terminated)expected_periodic+="\n";
    require(!periodic || (percent==50 && yalign==0 && !font_size && !late_density && source==expected_periodic),"Periodic reference requires the exact default-density giant midpoint fixture");
    int observed_reference_margin=0;
    unsigned stock_line_first=0,stock_line_last=0;std::string stock_line;
    std::vector<int> stock_cursors;
    std::vector<size_t> stock_hits;
    std::vector<uint8_t> stock_pixels;
    for (bool embedded : {false, true}) {
        if(late_density) { gtk_css_provider_load_from_data(font.provider,"textview { font-size: 13px; }",-1);gtk_window_set_default_size(window,560,216);settle_viewport(); }
        GtkWidget *editor = embedded ? mount(window, source) : nullptr;
        auto *view = embedded ? editor_text_view(editor) : mount_stock_view(window, periodic ? reference.display : fixture.display, GTK_WRAP_WORD_CHAR);
        if(!editor && periodic) {
            auto *layout=pango_layout_new(gtk_text_view_get_ltr_context(view));pango_layout_set_text(layout,reference.display.data(),reference.display.size());pango_layout_set_width(layout,545*PANGO_SCALE);pango_layout_set_wrap(layout,PANGO_WRAP_WORD_CHAR);
            PangoRectangle logical;pango_layout_line_get_extents(pango_layout_get_line_readonly(layout,1),nullptr,&logical);
            if(!uniform)require(shift==380928 && shift/62==6144 && (int64_t(shift/62)*logical.height)%PANGO_SCALE==0,"Periodic reference does not preserve native baseline phase");
            const auto margin=reference_margin.value_or(int((int64_t(shift/62)*logical.height)/PANGO_SCALE));observed_reference_margin=margin;gtk_text_view_set_top_margin(view,margin);g_object_unref(layout);
        }
        if (editor) { editor_set_native_wrap(editor, GTK_WRAP_WORD_CHAR); require(editor_reveal(editor, target), "Middle reveal failed"); }
        for (int turn = 0; turn < 8; ++turn) settle_viewport();
        if(editor && (periodic || g_getenv("HICKORY_TEST_MIDDLE_PREPARED"))) {
            const auto until=g_get_monotonic_time()+60*G_TIME_SPAN_SECOND;
            while(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))!=2 && g_get_monotonic_time()<until) { while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000); }
            require(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))==2 && GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-complete"))==2,"Prepared middle scene has no current native rows");
            if(periodic)require(GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(view),"hickory-test-native-rows"))==expected_native_rows+1,"Giant paragraph did not produce the expected native rows");
            require(editor_reveal(editor,target),"Prepared middle reveal failed");for(int turn=0;turn<8;++turn)settle_viewport();
        }
        size_t density_initial_span=0;
        if(late_density) {
            require(percent==0 || g_getenv("HICKORY_TEST_MIDDLE_PREPARED"),"Late density requires a head or prepared middle scene");
            if(editor) {
                density_initial_span=editor_source_offset(editor,gtk_text_buffer_get_char_count(gtk_text_view_get_buffer(view))).value()-editor_source_offset(editor,0).value();
                require(density_initial_span>0 && density_initial_span<=8192,"Late density did not start from a reduced source window");
            }
            const auto barrier=(directory/"density-native-pause").string();
            if(editor && std::string_view(late_density)=="font4")g_setenv("HICKORY_NATIVE_ROWS_CANCEL_BARRIER",barrier.c_str(),TRUE);
            if(std::string_view(late_density)=="font4")gtk_css_provider_load_from_data(font.provider,"textview { font-size: 4px; }",-1);
            else gtk_window_set_default_size(window,560,700);
            for(int turn=0;turn<8;++turn)settle_viewport();
            if(editor && std::string_view(late_density)=="font4") {
                const auto until=g_get_monotonic_time()+3*G_TIME_SPAN_SECOND;
                while(!std::filesystem::exists(barrier) && g_get_monotonic_time()<until) { while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000); }
                g_unsetenv("HICKORY_NATIVE_ROWS_CANCEL_BARRIER");
                require(std::filesystem::exists(barrier) && GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))==1,"Late font did not exercise pending native metadata");
                require(gtk_text_buffer_get_char_count(gtk_text_view_get_buffer(view))>8192,"Late font waited for full metadata before expanding readable coverage");
            }
        }
        const auto deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        GtkTextIter point; auto *buffer = gtk_text_view_get_buffer(view); int offset = -1;
        while (g_get_monotonic_time() < deadline) {
            settle_viewport();
            if (editor) {
                for (int n = 0; n <= gtk_text_buffer_get_char_count(buffer); ++n)
                    if (editor_source_offset(editor, n) == std::optional<size_t>(target)) { offset = n; break; }
            } else { const auto &mapping=periodic ? reference.native_source : fixture.native_source;offset=int(std::lower_bound(mapping.begin(),mapping.end(),target-shift)-mapping.begin()); }
            if (offset >= 0) break;
        }
        require(offset >= 0, "Middle caret was not admitted");
        gtk_text_buffer_get_iter_at_offset(buffer, &point, offset); gtk_text_buffer_place_cursor(buffer, &point);
        gtk_widget_grab_focus(GTK_WIDGET(view));
        gtk_text_view_scroll_to_iter(view, &point, 0, TRUE, 0, yalign); settle_viewport();
        const auto stem = directory/(embedded ? "middle-rust" : "middle-stock");
        capture_ready_frame(window, GTK_WIDGET(window), stem.string()+"-ready-window.png");
        GdkRectangle visible;
        const auto read_hits = [&] {
            gtk_text_view_get_visible_rect(view, &visible);
            std::vector<size_t> hits;
            for (int y : {24, 72, 120, 168}) for (int x : {40, 160, 320, 480}) {
                GtkTextIter hit; gtk_text_view_get_iter_at_location(view, &hit, visible.x + x, visible.y + y);
                const auto n = gtk_text_iter_get_offset(&hit);
                hits.push_back(editor ? editor_source_offset(editor,n).value() : (periodic ? reference.native_source.at(n)+shift : fixture.native_source.at(n)));
            }
            return hits;
        };
        auto hits = read_hits();
        const auto ready_deadline = g_get_monotonic_time() + 5 * G_TIME_SPAN_SECOND;
        size_t readiness_polls = 0;
        while (editor && hits != stock_hits && g_get_monotonic_time() < ready_deadline) {
            settle_viewport();
            capture_ready_frame(window, GTK_WIDGET(window), {});
            hits = read_hits(); ++readiness_polls;
        }
        GtkTextIter insert; gtk_text_buffer_get_iter_at_mark(buffer, &insert, gtk_text_buffer_get_insert(buffer));
        GdkRectangle strong, weak; gtk_text_view_get_cursor_locations(view, &insert, &strong, &weak);
        std::vector<int> cursors;
        for (const auto &cursor : {strong, weak}) {
            cursors.push_back(cursor.x-visible.x); cursors.push_back(cursor.y-visible.y);
            cursors.push_back(cursor.width); cursors.push_back(cursor.height);
        }
        if(line_profile) {
#if GTK_CHECK_VERSION(4, 22, 0)
            auto *accessible=GTK_ACCESSIBLE_TEXT(view);auto *api=GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
            require(api->get_contents_at,"Periodic reference LINE getter is unavailable");
            const auto selected=editor ? editor_source_selection(editor) : std::optional<SourceSelection>{};
            const std::unique_ptr<HickEditorSnapshot,decltype(&hick_editor_release)> revision(editor ? hick_editor_preview_replace(editor_snapshot(editor),0,0,nullptr,0) : nullptr,hick_editor_release);
            const auto before=visible;GBytes *bytes=nullptr;unsigned first=0,last=0;
            const auto until=g_get_monotonic_time()+60*G_TIME_SPAN_SECOND;
            do {bytes=api->get_contents_at(accessible,unsigned(target-(editor ? 0 : shift)),GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE,&first,&last);
                if(bytes)break;while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000);
            }while(g_get_monotonic_time()<until);
            require(bytes,"Periodic accessible LINE did not become ready");gsize size=0;const auto *data=static_cast<const char *>(g_bytes_get_data(bytes,&size));std::string text(data,size);g_bytes_unref(bytes);
            if(!editor) {stock_line_first=first+unsigned(shift);stock_line_last=last+unsigned(shift);stock_line=std::move(text);}
            else {
                std::ofstream result(directory/"line.ini");result<<"[line]\nprofile="<<line_profile<<"\nexpectedFirst="<<stock_line_first<<"\nexpectedLast="<<stock_line_last<<"\nactualFirst="<<first<<"\nactualLast="<<last<<"\nbytesExact="<<(text==stock_line)<<"\n";
                require(first==stock_line_first && last==stock_line_last && text==stock_line,"Periodic accessible LINE differs from the independent stock reference");
                const auto after=editor_source_selection(editor);gtk_text_view_get_visible_rect(view,&visible);
                require(selected && after && selected->anchor==after->anchor && selected->caret==after->caret && hick_editor_snapshot_matches(revision.get(),editor_snapshot(editor)),"Periodic LINE query changed source or selection");
                require(before.x==visible.x && before.y==visible.y && before.width==visible.width && before.height==visible.height,"Periodic LINE query changed the native viewport");
                result<<"sourceSelectionViewportExact=true\n";require(bool(result),"Could not save periodic LINE receipt");
            }
#else
            require(false,"Periodic LINE profile requires GTK 4.22+");
#endif
        }
        const auto pixels = capture_physical_text_view(window, view, stem.string()+".png", stem.string()+".node");
        std::ofstream receipt(stem.string()+".txt"); receipt << "target=" << target << "\nhead=" << (editor ? editor_source_offset(editor,0).value() : shift)
            << "\ntail=" << (editor ? editor_source_offset(editor,gtk_text_buffer_get_char_count(buffer)).value() : (periodic ? reference.native_source.back()+shift : fixture.native_source.back()))
            << "\nperiodicReference=" << periodic << "\nreferenceSourceShift=" << shift << "\nreferenceBytes=" << (periodic ? reference_source.size() : source.size())
            << "\nvisibleY=" << visible.y << "\nyalign=" << yalign << "\nreadinessPolls=" << readiness_polls << "\n";
        if(periodic)receipt << "periodicGlyphs=" << (han ? "han" : latin ? "latin" : "words") << "\nperiodicContext=" << (context_profile ? context_profile : "rtl")
            << "\nreferenceRowStep=" << reference_row_step << "\nreferenceRowShift=" << reference_row_shift << "\nreferenceMargin=" << observed_reference_margin
            << "\nexpectedNativeRows=" << expected_native_rows << "\n";
        receipt << "input=" << (input_path ? input_path : "built-in-rtl") << "\ninputBytes=" << source.size()
            << "\ninputSha256=" << input_sha256 << "\n";
        auto *description=pango_font_description_to_string(pango_context_get_font_description(gtk_text_view_get_ltr_context(view)));
        receipt << "densityInitialSourceSpan=" << density_initial_span << "\n";
        receipt << "preparedReveal=" << (g_getenv("HICKORY_TEST_MIDDLE_PREPARED") ? "true" : "false") << "\n";
        receipt << "lateDensity=" << (late_density ? late_density : "none") << "\n";
        receipt << "requestedFontSize=" << (font_size ? font_size : "default") << "\nfont=" << description
            << "\nvisibleWidth=" << visible.width << "\nvisibleHeight=" << visible.height
            << "\nmountedNativeScalars=" << gtk_text_buffer_get_char_count(buffer) << "\n";g_free(description);
        for (auto hit : hits) receipt << "hit=" << hit << "\n";
        for (auto cursor : cursors) receipt << "cursor=" << cursor << "\n";
        if (!embedded) { stock_hits=hits; stock_pixels=pixels; stock_cursors=cursors; }
        else {
            check_text(editor, source);
            size_t different = 0; for (size_t n=0;n<std::min(pixels.size(),stock_pixels.size());n+=4)
                if (!std::equal(pixels.begin()+n,pixels.begin()+n+4,stock_pixels.begin()+n)) ++different;
            std::ofstream result(directory/"comparison.txt"); result << "hitGridMatches=" << (hits==stock_hits) << "\ncursorRectanglesMatch=" << (cursors==stock_cursors) << "\nrasterDimensionsMatch=" << (pixels.size()==stock_pixels.size()) << "\nrasterDifferentPixels=" << different << "\n"; result.close();
            const auto selection = editor_source_selection(editor);
            require(selection && selection->anchor == target && selection->caret == target, "Middle row arrival changed the authored caret");
            require(cursors==stock_cursors, "Middle native cursor rectangles differ from stock");
            require(hits==stock_hits, "Middle source hit grid differs from stock");
            require(pixels==stock_pixels, "Middle physical raster differs from stock");
            require(editor_source_offset(editor,gtk_text_buffer_get_char_count(buffer)).value() < fixture.native_source.back(), "Middle test retained whole-source EOF");
            if(prefix_edits && percent==0) {
                g_signal_emit_by_name(view,"insert-at-cursor","Z");check_text(editor,"Z"+source);
                const auto typed=editor_source_selection(editor).value();require(typed.anchor==1 && typed.caret==1,"Head typing lost its source caret");
                g_signal_emit_by_name(view,"backspace");check_text(editor,source);
                require(gtk_widget_activate_action(GTK_WIDGET(view),"text.undo",nullptr),"Could not Undo head backspace");check_text(editor,"Z"+source);
                require(gtk_widget_activate_action(GTK_WIDGET(view),"text.redo",nullptr),"Could not Redo head backspace");check_text(editor,source);
                g_signal_emit_by_name(view,"select-all",TRUE);g_signal_emit_by_name(view,"backspace");check_text(editor,"");
                require(gtk_widget_activate_action(GTK_WIDGET(view),"text.undo",nullptr),"Could not Undo whole-source head deletion");check_text(editor,source);
                std::ofstream edits(directory/"head-edits.ini");edits<<"[edits]\ntyping=true\nsourceCaret=true\nbackspace=true\nundoRedo=true\nselectAllDeleteUndo=true\n";require(bool(edits),"Could not retain head edit receipt");
            } else if(prefix_edits) check_native_prefix_edits(editor,view,source,directory);
        }
    }
}
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
struct NativeLineOracleRow { unsigned first, last; size_t byte_first, byte_last; };

std::string native_line_input(const std::filesystem::path &input) {
    std::ifstream file(input,std::ios::binary);require(bool(file),"Could not read native LINE input");
    std::string source((std::istreambuf_iterator<char>(file)),{});
    require(!source.empty() && source.size()<=G_MAXINT && source.find_first_of(std::string("\0\r\n",3))==std::string::npos
        && g_utf8_validate(source.data(),source.size(),nullptr),"LINE measurement needs one nonempty UTF-8 paragraph without NUL/CR/LF");
    require(source.find("\xc2\x85")==std::string::npos && source.find("\xe2\x80\xa8")==std::string::npos
        && source.find("\xe2\x80\xa9")==std::string::npos,"LINE measurement input contains a paragraph/line separator");
    require(g_utf8_strlen(source.data(),source.size())>65536,"LINE measurement needs an oversized paragraph");
    return source;
}

std::string native_line_sha256(std::string_view source) {
    auto *hash=g_compute_checksum_for_data(G_CHECKSUM_SHA256,reinterpret_cast<const guchar *>(source.data()),source.size());
    std::string result(hash);g_free(hash);return result;
}

int native_line_width(GtkTextView *view) {
    GdkRectangle visible;gtk_text_view_get_visible_rect(view,&visible);
    return visible.width-1-gtk_text_view_get_left_margin(view)-gtk_text_view_get_right_margin(view);
}

std::string native_line_style(GtkTextView *view) {
    auto *context=gtk_text_view_get_ltr_context(view);auto *map=pango_context_get_font_map(context);
    require(PANGO_IS_CAIRO_FONT_MAP(map),"LINE oracle needs a native PangoCairo map");
    auto *font=pango_font_description_to_string(pango_context_get_font_description(context));
    std::ostringstream out;
    out << native_line_width(view) << ';' << gtk_text_view_get_indent(view) << ';' << gtk_text_view_get_wrap_mode(view)
        << ';' << std::quoted(font) << ';' << std::quoted(pango_language_to_string(pango_context_get_language(context)))
        << ';' << pango_context_get_base_dir(context) << ';' << pango_context_get_base_gravity(context)
        << ';' << pango_context_get_gravity_hint(context) << ';' << pango_context_get_round_glyph_positions(context)
        << ';' << pango_cairo_font_map_get_font_type(PANGO_CAIRO_FONT_MAP(map)) << ';' << std::hexfloat
        << pango_cairo_font_map_get_resolution(PANGO_CAIRO_FONT_MAP(map)) << ';' << pango_cairo_context_get_resolution(context);
    g_free(font);
    if (const auto *matrix=pango_context_get_matrix(context)) out << ";matrix;" << matrix->xx << ';' << matrix->xy << ';' << matrix->yx << ';' << matrix->yy << ';' << matrix->x0 << ';' << matrix->y0;
    else out << ";no-matrix";
    if (const auto *options=pango_cairo_context_get_font_options(context)) out << ";options;" << cairo_font_options_get_antialias(options)
        << ';' << cairo_font_options_get_subpixel_order(options) << ';' << cairo_font_options_get_hint_style(options) << ';' << cairo_font_options_get_hint_metrics(options);
    else out << ";no-options";
    if (auto *tabs=gtk_text_view_get_tabs(view)) { auto *text=pango_tab_array_to_string(tabs);out << ";tabs;" << std::quoted(text);g_free(text);pango_tab_array_free(tabs); }
    else out << ";no-tabs";
    return out.str();
}

void write_native_line_oracle(GtkWindow *window, const std::filesystem::path &input, const std::filesystem::path &directory) {
    require(std::filesystem::create_directory(directory),"Supply a new native LINE oracle directory");
    const auto source=native_line_input(input);
    auto *stock=mount_stock_view(window,"native row oracle",GTK_WRAP_WORD_CHAR);settle_viewport();
    const auto style=native_line_style(stock);const auto width=native_line_width(stock);
    require(width>0 && width<=G_MAXINT/PANGO_SCALE,"Native LINE oracle width is invalid");
    const std::unique_ptr<PangoLayout,decltype(&g_object_unref)> layout(pango_layout_new(gtk_text_view_get_ltr_context(stock)),g_object_unref);
    pango_layout_set_text(layout.get(),source.data(),int(source.size()));pango_layout_set_width(layout.get(),width*PANGO_SCALE);
    pango_layout_set_indent(layout.get(),gtk_text_view_get_indent(stock)*PANGO_SCALE);pango_layout_set_wrap(layout.get(),PANGO_WRAP_WORD_CHAR);
    if (auto *tabs=gtk_text_view_get_tabs(stock)) { pango_layout_set_tabs(layout.get(),tabs);pango_tab_array_free(tabs); }
    std::ofstream rows(directory/"rows.tsv",std::ios::binary);require(bool(rows),"Could not create native LINE oracle rows");
    rows << "HICKORY_NATIVE_LINE_RANGES_V1\n";
    size_t byte=0,count=0;unsigned scalar=0;
    const auto advance=[&](size_t target) { require(target>=byte && target<=source.size(),"Native LINE oracle byte range is invalid");while(byte<target) { byte=size_t(g_utf8_next_char(source.data()+byte)-source.data());++scalar; }return scalar; };
    for (auto *node=pango_layout_get_lines_readonly(layout.get());node;node=node->next) {
        const auto *line=static_cast<const PangoLayoutLine *>(node->data);
        require(line->start_index>=0 && line->length>=0,"Native LINE oracle returned a negative byte range");
        const auto first=advance(size_t(line->start_index));const auto last=advance(size_t(line->start_index)+size_t(line->length));
        rows << first << '\t' << last << '\t' << line->start_index << '\t' << size_t(line->start_index)+size_t(line->length) << '\n';++count;
    }
    rows.close();require(bool(rows),"Native LINE oracle row write failed");
    const std::unique_ptr<GKeyFile,decltype(&g_key_file_unref)> receipt(g_key_file_new(),g_key_file_unref);
    g_key_file_set_string(receipt.get(),"oracle","kind","whole native Pango paragraph; separate process from measured editor");
    g_key_file_set_string(receipt.get(),"input","sha256",native_line_sha256(source).c_str());g_key_file_set_uint64(receipt.get(),"input","bytes",source.size());
    g_key_file_set_string(receipt.get(),"native","style",style.c_str());g_key_file_set_uint64(receipt.get(),"native","rows",count);
    require(g_key_file_save_to_file(receipt.get(),(directory/"oracle.ini").c_str(),nullptr),"Could not save native LINE oracle metadata");
}

void measure_accessible_rows(GtkWindow *window, const std::filesystem::path &input,
    const std::filesystem::path &oracle_directory, const std::filesystem::path &directory) {
    g_object_set(gtk_settings_get_default(),"gtk-enable-animations",FALSE,nullptr);
    require(std::filesystem::create_directory(directory),"Supply a new accessible LINE measurement directory");
    const std::unique_ptr<GKeyFile,decltype(&g_key_file_unref)> receipt(g_key_file_new(),g_key_file_unref),oracle(g_key_file_new(),g_key_file_unref);
    const auto persist=[&] { require(g_key_file_save_to_file(receipt.get(),(directory/"measure.ini").c_str(),nullptr),"Could not save accessible LINE measurements"); };
    const auto memory=[&](const char *phase) {
        std::ifstream status("/proc/self/status");unsigned found=0;
        for (std::string line;std::getline(status,line);) {
            if(line.starts_with("VmRSS:")) { g_key_file_set_uint64(receipt.get(),phase,"rssKiB",std::stoull(line.substr(6)));++found; }
            if(line.starts_with("VmHWM:")) { g_key_file_set_uint64(receipt.get(),phase,"processPeakRssKiB",std::stoull(line.substr(6)));++found; }
        }
        require(found==2,"Linux LINE measurement memory fields are incomplete");persist();
    };
    memory("beforeInput");const auto source=native_line_input(input);const auto input_hash=native_line_sha256(source);
    require(g_key_file_load_from_file(oracle.get(),(oracle_directory/"oracle.ini").c_str(),G_KEY_FILE_NONE,nullptr),"Could not read native LINE oracle metadata");
    auto *expected_hash=g_key_file_get_string(oracle.get(),"input","sha256",nullptr);require(expected_hash,"Native LINE oracle input hash is missing");
    const bool same_input=input_hash==expected_hash;g_free(expected_hash);require(same_input,"Native LINE oracle input differs from measured source");
    const auto scalar_count=unsigned(g_utf8_strlen(source.data(),source.size()));
    const auto row_count=g_key_file_get_uint64(oracle.get(),"native","rows",nullptr);
    require(row_count && row_count<=size_t(scalar_count)+1,"Native LINE oracle row count is invalid");
    std::ifstream table(oracle_directory/"rows.tsv",std::ios::binary);std::string header;std::getline(table,header);
    require(header=="HICKORY_NATIVE_LINE_RANGES_V1","Native LINE oracle format is unsupported");
    std::vector<NativeLineOracleRow> expected;expected.reserve(row_count);
    for (size_t n=0;n<row_count;++n) {
        NativeLineOracleRow row;require(bool(table>>row.first>>row.last>>row.byte_first>>row.byte_last),"Native LINE oracle row is missing");
        require(row.first<=row.last && row.last<=scalar_count && row.byte_first<=row.byte_last && row.byte_last<=source.size(),"Native LINE oracle range is invalid");expected.push_back(row);
    }
    std::string trailing;require(!(table>>trailing),"Native LINE oracle has extra records");
    g_key_file_set_string(receipt.get(),"input","sha256",input_hash.c_str());g_key_file_set_uint64(receipt.get(),"input","bytes",source.size());
    g_key_file_set_string(receipt.get(),"scope","memory","whole Linux probe including input and oracle records; excludes the separate native oracle process");
    g_key_file_set_string(receipt.get(),"scope","query","direct GTKAccessibleText LINE API, not a screen-reader client");
    g_key_file_set_boolean(receipt.get(),"scope","animationsEnabled",FALSE);memory("inputAndOracle");
    struct Pulse {
        gint64 last=g_get_monotonic_time(),maximum=0;size_t count=0;guint timer=0;
        Pulse() { timer=g_timeout_add(5,+[](gpointer value)->gboolean { auto &p=*static_cast<Pulse *>(value);const auto now=g_get_monotonic_time();p.maximum=std::max(p.maximum,now-p.last);p.last=now;++p.count;return G_SOURCE_CONTINUE; },this); }
        void stop() { if(timer) g_source_remove(std::exchange(timer,0)); }
        ~Pulse() { stop(); }
    } pulse;
    const auto began=g_get_monotonic_time();auto *editor=mount(window,source);auto *view=editor_text_view(editor);editor_set_native_wrap(editor,GTK_WRAP_WORD_CHAR);
    capture_ready_frame(window,GTK_WIDGET(view),directory/"initial.png");g_key_file_set_int64(receipt.get(),"timing","openToPaintUs",g_get_monotonic_time()-began);
    auto *expected_style=g_key_file_get_string(oracle.get(),"native","style",nullptr);require(expected_style,"Native LINE oracle style is missing");
    const auto style=native_line_style(view);const bool same_style=style==expected_style;g_free(expected_style);
    g_key_file_set_string(receipt.get(),"native","style",style.c_str());persist();require(same_style,"Native LINE oracle style differs from measured view");
    const std::unique_ptr<HickEditorSnapshot,decltype(&hick_editor_release)> revision(hick_editor_preview_replace(editor_snapshot(editor),0,0,nullptr,0),hick_editor_release);
    require(bool(revision),"Could not retain LINE measurement source");const auto selected=editor_source_selection(editor).value();
    const auto x=gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view))),y=gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view)));
    auto *accessible=GTK_ACCESSIBLE_TEXT(view);auto *api=GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);require(api->get_contents && api->get_contents_at,"Native accessible LINE API is unavailable");
    memory("firstPaint");
    if(auto *activate=api->get_contents(accessible,0,0)) g_bytes_unref(activate);
    const auto requested=g_get_monotonic_time();const auto deadline=requested+60*G_TIME_SPAN_SECOND;
    const unsigned prefix_length=32;const auto prefix_bytes=size_t(g_utf8_offset_to_pointer(source.data(),prefix_length)-source.data());
    size_t readable_checks=0;bool moved=false,ready=false;unsigned first=0,last=0;
    do {
        while(g_main_context_iteration(nullptr,FALSE)) {}g_usleep(1000);
        if(auto *bytes=api->get_contents_at(accessible,scalar_count-1,GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE,&first,&last)) { g_bytes_unref(bytes);ready=true;break; }
        if(auto *bytes=api->get_contents(accessible,0,prefix_length)) {
            gsize length=0;const auto *text=g_bytes_get_data(bytes,&length);const bool matches=length==prefix_bytes && std::memcmp(text,source.data(),length)==0;g_bytes_unref(bytes);
            require(matches,"Readable source prefix changed during LINE preparation");++readable_checks;
            if(!moved) {
                g_printerr("LINE_WAIT_NATIVE_INPUT time_us=%" G_GINT64_FORMAT "\n",g_get_monotonic_time());
                const auto action=g_get_monotonic_time();g_signal_emit_by_name(view,"move-cursor",GTK_MOVEMENT_LOGICAL_POSITIONS,1,FALSE);
                const auto forward=editor_source_selection(editor).value();require(forward.caret>selected.caret,"Native cursor did not move while LINE was pending");
                g_signal_emit_by_name(view,"move-cursor",GTK_MOVEMENT_LOGICAL_POSITIONS,-1,FALSE);
                g_key_file_set_int64(receipt.get(),"inputAction","rightLeftDispatchUs",g_get_monotonic_time()-action);moved=true;
            }
        }
    } while(g_get_monotonic_time()<deadline);
    pulse.stop();g_key_file_set_boolean(receipt.get(),"rows","ready",ready);g_key_file_set_uint64(receipt.get(),"rows","readablePrefixChecks",readable_checks);
    g_key_file_set_int64(receipt.get(),"timing","lineWaitUs",g_get_monotonic_time()-requested);g_key_file_set_uint64(receipt.get(),"heartbeat","count",pulse.count);g_key_file_set_int64(receipt.get(),"heartbeat","maximumGapUs",pulse.maximum);
    auto *busy=gtk_test_accessible_check_state(GTK_ACCESSIBLE(view),GTK_ACCESSIBLE_STATE_BUSY,TRUE);g_key_file_set_boolean(receipt.get(),"rows","busyAtReturn",busy==nullptr);g_free(busy);
    memory("lineReady");require(ready,"Accessible LINE did not become ready within its deadline");require(readable_checks && moved,"No readable source/native input was observed while LINE was pending");
    const auto verify_began=g_get_monotonic_time();gint64 maximum_getter=0;size_t verified=0;
    for(const auto &row:expected) {
        first=last=G_MAXUINT;const auto query=g_get_monotonic_time();auto *bytes=api->get_contents_at(accessible,row.first,GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE,&first,&last);
        maximum_getter=std::max(maximum_getter,g_get_monotonic_time()-query);
        gsize size=0;const auto *text=bytes ? g_bytes_get_data(bytes,&size) : nullptr;
        const bool matches=bytes && first==row.first && last==row.last && size==row.byte_last-row.byte_first && std::memcmp(text,source.data()+row.byte_first,size)==0;
        if(bytes) g_bytes_unref(bytes);
        if(!matches) {
            g_key_file_set_uint64(receipt.get(),"mismatch","row",verified);g_key_file_set_uint64(receipt.get(),"mismatch","expectedFirst",row.first);g_key_file_set_uint64(receipt.get(),"mismatch","expectedLast",row.last);
            g_key_file_set_uint64(receipt.get(),"mismatch","actualFirst",first);g_key_file_set_uint64(receipt.get(),"mismatch","actualLast",last);persist();require(false,"Accessible LINE differs from whole native oracle");
        }
        ++verified;
    }
    g_key_file_set_uint64(receipt.get(),"rows","verified",verified);g_key_file_set_int64(receipt.get(),"timing","verifyAllRowsUs",g_get_monotonic_time()-verify_began);g_key_file_set_int64(receipt.get(),"timing","maximumCachedGetterUs",maximum_getter);
    check_text(editor,source);const auto after=editor_source_selection(editor).value();
    require(hick_editor_snapshot_matches(revision.get(),editor_snapshot(editor)) && after.anchor==selected.anchor && after.caret==selected.caret,"LINE preparation changed source revision or selection");
    g_key_file_set_double(receipt.get(),"reading","beforeX",x);g_key_file_set_double(receipt.get(),"reading","beforeY",y);
    g_key_file_set_double(receipt.get(),"reading","afterX",gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view))));
    g_key_file_set_double(receipt.get(),"reading","afterY",gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view))));persist();
    require(x==gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view))) && y==gtk_adjustment_get_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view))),"LINE preparation moved the reading position");
    capture_ready_frame(window,GTK_WIDGET(view),directory/"ready.png");memory("verified");
    GtkWidget *weak=GTK_WIDGET(view);g_object_add_weak_pointer(G_OBJECT(view),reinterpret_cast<gpointer *>(&weak));gtk_window_set_child(window,nullptr);settle_viewport();
    g_key_file_set_boolean(receipt.get(),"lifetime","nativeViewReleased",weak==nullptr);if(weak) g_object_remove_weak_pointer(G_OBJECT(weak),reinterpret_cast<gpointer *>(&weak));memory("afterClose");
}


void check_accessible_row_cancellation(GtkWindow *window, const std::filesystem::path &input,
    const std::filesystem::path &directory, std::string_view scenario) {
    require(scenario=="stale" || scenario=="closed","Unknown row cancellation scenario");
    require(std::filesystem::create_directory(directory),"Supply a new row cancellation directory");
    const auto barrier=std::filesystem::absolute(directory/"partial").string();
    g_setenv("HICKORY_A11Y_ROWS_CANCEL_BARRIER",barrier.c_str(),TRUE);
    const auto source=native_line_input(input);auto *editor=mount(window,source);auto *view=editor_text_view(editor);
    editor_set_native_wrap(editor,GTK_WRAP_WORD_CHAR);capture_ready_frame(window,GTK_WIDGET(view),directory/"initial.png");
    auto *accessible=GTK_ACCESSIBLE_TEXT(view);auto *api=GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
    const auto point=unsigned(g_utf8_strlen(source.data(),source.size())-1);
    const auto wait=[&](auto predicate,const char *message) {
        const auto deadline=g_get_monotonic_time()+60*G_TIME_SPAN_SECOND;
        while(!predicate() && g_get_monotonic_time()<deadline) { while(g_main_context_iteration(nullptr,FALSE)) {}g_usleep(1000); }
        require(predicate(),message);
    };
    wait([&] {
        if(auto *bytes=api->get_contents(accessible,0,1))g_bytes_unref(bytes);
        if(auto *bytes=api->get_contents_at(accessible,point,GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE,nullptr,nullptr))g_bytes_unref(bytes);
        return std::filesystem::exists(barrier);
    },"Row worker did not pause after partial output");
    std::ifstream partial(barrier);unsigned collected=0;partial>>collected;
    require(collected==64,"Row cancellation did not exercise actual partial collection");
    GWeakRef weak;g_weak_ref_init(&weak,view);
    if(scenario=="stale") {
        g_signal_emit_by_name(view,"insert-at-cursor","Q");check_text(editor,"Q"+source);
        auto *stale=api->get_contents_at(accessible,point,GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE,nullptr,nullptr);
        if(stale)g_bytes_unref(stale);require(!stale,"Cancelled source reused obsolete rows");
    } else gtk_window_set_child(window,nullptr);
    wait([&] { return std::filesystem::exists(barrier+".cancelled"); },"Partial row worker did not observe cancellation");
    if(scenario=="stale") {
        wait([&] {
            auto *bytes=api->get_contents_at(accessible,point+1,GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE,nullptr,nullptr);
            if(bytes)g_bytes_unref(bytes);return bytes!=nullptr;
        },"Current source rows did not recover after cancellation");
        check_text(editor,"Q"+source);capture_ready_frame(window,GTK_WIDGET(view),directory/"current.png");
        gtk_window_set_child(window,nullptr);
    }
    wait([&] { auto *value=g_weak_ref_get(&weak);if(value)g_object_unref(value);return value==nullptr; },"Cancelled row request retained the native view");
    g_weak_ref_clear(&weak);
    const auto drain=g_get_monotonic_time()+100*G_TIME_SPAN_MILLISECOND;
    do { while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000); } while(g_get_monotonic_time()<drain);
    std::ofstream receipt(directory/"verified.ini");receipt<<"[cancellation]\nscenario="<<scenario<<"\npartialRows="<<collected<<"\nobserved=true\nnativeViewReleased=true\n";
    require(bool(receipt),"Could not save cancellation receipt");
}
#endif

#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
void check_native_row_cancellation(GtkWindow *window, const std::filesystem::path &input,
    const std::filesystem::path &directory, std::string_view scenario) {
    require(scenario=="stale" || scenario=="closed" || scenario=="style","Unknown native row cancellation scenario");
    require(std::filesystem::create_directory(directory),"Supply a new native row cancellation directory");
    const auto barrier=std::filesystem::absolute(directory/"partial").string();
    g_setenv("HICKORY_NATIVE_ROWS_CANCEL_BARRIER",barrier.c_str(),TRUE);
    const auto source=native_line_input(input);auto *editor=mount(window,source);auto *view=editor_text_view(editor);
    editor_set_native_wrap(editor,GTK_WRAP_WORD_CHAR);capture_ready_frame(window,GTK_WIDGET(view),directory/"initial.png");
    const auto wait=[&](auto predicate,const char *message) {
        const auto deadline=g_get_monotonic_time()+60*G_TIME_SPAN_SECOND;
        while(!predicate() && g_get_monotonic_time()<deadline) { while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000); }
        require(predicate(),message);
    };
    wait([&] { return std::filesystem::exists(barrier); },"Native row worker did not pause after partial output");
    std::ifstream partial(barrier);unsigned collected=0;partial>>collected;
    require(collected==64,"Native cancellation did not exercise actual partial collection");
    auto *accessible=GTK_ACCESSIBLE_TEXT(view);auto *api=GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
    auto *context=gtk_accessible_get_at_context(GTK_ACCESSIBLE(view));
    require(context,"Shared native cancellation replay needs an active accessibility backend");g_object_unref(context);
    const auto count=unsigned(g_utf8_strlen(source.data(),source.size()));
    wait([&] {
        if(auto *bytes=api->get_contents(accessible,0,1))g_bytes_unref(bytes);
        auto *line=api->get_contents_at(accessible,count-1,GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE,nullptr,nullptr);
        if(line)g_bytes_unref(line);require(!line,"Partial native rows escaped through accessible LINE");
        return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-a11y-wait"))==2;
    },"Accessible LINE did not wait for matching native rows");
    auto *busy=gtk_test_accessible_check_state(GTK_ACCESSIBLE(view),GTK_ACCESSIBLE_STATE_BUSY,TRUE);
    const bool waiting_busy=busy==nullptr;g_free(busy);require(waiting_busy,"Shared native row wait was not Busy");
    auto *prefix=api->get_contents(accessible,0,1);require(prefix,"Shared row wait hid readable current source");
    gsize prefix_bytes=0;const auto *prefix_data=g_bytes_get_data(prefix,&prefix_bytes);
    const bool readable=prefix_bytes==size_t(g_utf8_next_char(source.data())-source.data()) && std::memcmp(prefix_data,source.data(),prefix_bytes)==0;
    g_bytes_unref(prefix);require(readable,"Shared row wait returned obsolete source prefix");
    check_text(editor,source);GWeakRef weak;g_weak_ref_init(&weak,view);
    const auto began=g_get_monotonic_time();
    if(scenario=="stale") {
        g_signal_emit_by_name(view,"insert-at-cursor","Q");check_text(editor,"Q"+source);
    } else if(scenario=="style") {
        const auto indent=gtk_text_view_get_indent(view);
        gtk_text_view_set_indent(view,indent+13);require(editor_reveal(editor,0),"Could not refresh changed native style");
        gtk_text_view_set_indent(view,indent);require(editor_reveal(editor,0),"Could not restore native style");check_text(editor,source);
    } else gtk_window_set_child(window,nullptr);
    wait([&] { return std::filesystem::exists(barrier+".cancelled"); },"Partial native row worker did not observe cancellation");
    const auto cancellation_us=g_get_monotonic_time()-began;
    if(scenario!="closed") {
        wait([&] { return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))==2; },"Current native rows did not recover after cancellation");
        require(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-complete"))==2,"Recovered native context is incomplete");
        const auto expected=scenario=="stale" ? "Q"+source : source;check_text(editor,expected);
        const auto expected_count=unsigned(g_utf8_strlen(expected.data(),expected.size()));
        wait([&] {
            unsigned first=0,last=0;auto *bytes=api->get_contents_at(accessible,expected_count-1,GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE,&first,&last);
            if(!bytes)return false;gsize size=0;const auto *text=g_bytes_get_data(bytes,&size);
            bool matches=first<last && last==expected_count;
            if(matches) { const auto *begin=g_utf8_offset_to_pointer(expected.data(),first);const auto *end=expected.data()+expected.size();matches=size==size_t(end-begin) && std::memcmp(text,begin,size)==0; }
            g_bytes_unref(bytes);require(matches,"Shared LINE recovery returned obsolete bounds or bytes");return true;
        },"Shared LINE did not recover for current native rows");
        capture_ready_frame(window,GTK_WIDGET(view),directory/"current.png");gtk_window_set_child(window,nullptr);
    }
    wait([&] { auto *value=g_weak_ref_get(&weak);if(value)g_object_unref(value);return value==nullptr; },"Cancelled native row request retained the view");
    g_weak_ref_clear(&weak);
    const auto drain=g_get_monotonic_time()+100*G_TIME_SPAN_MILLISECOND;
    do { while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000); } while(g_get_monotonic_time()<drain);
    std::ofstream receipt(directory/"verified.ini");receipt<<"[cancellation]\nscenario="<<scenario<<"\npartialRows="<<collected<<"\nobserved=true\nsharedConsumerWait=true\nnativeViewReleased=true\ncancellationUs="<<cancellation_us<<"\n";
    require(bool(receipt),"Could not save native cancellation receipt");
}
#endif

#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
void check_native_row_reveal(GtkWindow *window, const std::filesystem::path &directory) {
    require(std::filesystem::create_directory(directory),"Supply a new native reveal directory");
    std::string source="مرحبا A(";for(int n=0;n<30000;++n)source+="alpha beta gamma delta epsilon ";source+=") אב";
    auto *editor=mount(window,source);auto *view=editor_text_view(editor);editor_set_native_wrap(editor,GTK_WRAP_WORD_CHAR);
    const std::unique_ptr<HickEditorSnapshot,decltype(&hick_editor_release)> revision(hick_editor_preview_replace(editor_snapshot(editor),0,0,nullptr,0),hick_editor_release);
    const auto deadline=g_get_monotonic_time()+60*G_TIME_SPAN_SECOND;
    while(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))!=2 && g_get_monotonic_time()<deadline) {
        while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000);
    }
    require(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))==2,"Native metadata did not become ready");
    const auto length=hick_editor_utf16_length(editor_snapshot(editor));size_t verified=0;
    for(const auto target:{length/4,length/2,length*3/4,length}) {
        require(editor_reveal(editor,target),"Completed native rows made requested source unreachable");
        const auto selected=editor_source_selection(editor).value();
        require(selected.anchor==target && selected.caret==target,"Native reveal selected another source offset");
        auto *buffer=gtk_text_view_get_buffer(view);GtkTextIter caret;
        gtk_text_buffer_get_iter_at_mark(buffer,&caret,gtk_text_buffer_get_insert(buffer));
        require(editor_source_offset(editor,gtk_text_iter_get_offset(&caret))==std::optional<size_t>(target),"Native caret did not map to requested source");
        ++verified;
    }
    check_text(editor,source);require(hick_editor_snapshot_matches(revision.get(),editor_snapshot(editor)),"Reveal changed source revision");
    GWeakRef weak;g_weak_ref_init(&weak,view);gtk_window_set_child(window,nullptr);
    const auto until=g_get_monotonic_time()+G_TIME_SPAN_SECOND;
    do {while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000);}while(g_get_monotonic_time()<until);
    auto *alive=g_weak_ref_get(&weak);const bool released=alive==nullptr;if(alive)g_object_unref(alive);g_weak_ref_clear(&weak);
    require(released,"Source reveal retained the native view");
    std::ofstream receipt(directory/"reveal.ini");receipt<<"[reveal]\nverified="<<verified<<"\nsourceRevisionUnchanged=true\nnativeViewReleased=true\n";
    require(bool(receipt),"Could not save source reveal receipt");
}
void check_accessible_prefix_reads(const std::filesystem::path &directory) {
    require(std::filesystem::create_directory(directory),"Supply a new prefix-read directory");
    std::string source="مرحبا A🐝 é\r\n";source.push_back('\0');source+="\rX";
    std::string expected="مرحبا A🐝 é\n␀␍X";
    for(int n=0;n<10000;++n){source+="line café\r\n";expected+="line café\n";}
    auto *editor=create_editor(source);require(editor,"Could not create prefix-read editor");g_object_ref_sink(editor);
    auto *view=editor_text_view(editor);auto *accessible=GTK_ACCESSIBLE_TEXT(view);auto *api=GTK_ACCESSIBLE_TEXT_GET_IFACE(accessible);
    const std::unique_ptr<HickEditorSnapshot,decltype(&hick_editor_release)> revision(hick_editor_preview_replace(editor_snapshot(editor),0,0,nullptr,0),hick_editor_release);
    const auto selected=editor_source_selection(editor).value();
    GWeakRef weak;g_weak_ref_init(&weak,view);size_t verified=0;
    for(const auto [first,last]:std::vector<std::pair<unsigned,unsigned>>{{0,0},{0,1},{0,3},{0,32},{3,17},{16000,16300}}) {
        g_object_set_data(G_OBJECT(view),"hickory-test-prefix-read",nullptr);
        auto *bytes=api->get_contents(accessible,first,last);require(bytes,"Pre-coordinate prefix read returned no bytes");
        gsize size=0;const auto *actual=g_bytes_get_data(bytes,&size);
        const auto *begin=g_utf8_offset_to_pointer(expected.data(),first),*end=g_utf8_offset_to_pointer(expected.data(),last);
        const bool matches=size==size_t(end-begin) && (!size || std::memcmp(actual,begin,size)==0);g_bytes_unref(bytes);
        require(matches,"Pre-coordinate prefix normalized bounds or bytes differ");
        require(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-prefix-read"))==1,"Prefix witness did not exercise the bounded path");++verified;
    }
    check_text(editor,source);const auto after=editor_source_selection(editor).value();
    require(hick_editor_snapshot_matches(revision.get(),editor_snapshot(editor)) && selected.anchor==after.anchor && selected.caret==after.caret,"Prefix reads changed source or selection");
    g_object_unref(editor);const auto until=g_get_monotonic_time()+G_TIME_SPAN_SECOND;
    do {while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000);}while(g_get_monotonic_time()<until);
    auto *alive=g_weak_ref_get(&weak);const bool released=alive==nullptr;if(alive)g_object_unref(alive);g_weak_ref_clear(&weak);
    require(released,"Prefix read retained the native view");
    std::ofstream receipt(directory/"prefix.ini");receipt<<"[prefix]\nverified="<<verified<<"\nbounded=true\nsourceSelectionUnchanged=true\nnativeViewReleased=true\n";
    require(bool(receipt),"Could not save bounded prefix receipt");
}
#endif

#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
void record_native_process_memory(GKeyFile *receipt,const char *phase) {
    std::ifstream status("/proc/self/status");require(bool(status),"Linux process memory is unavailable");unsigned found=0;guint64 rss=0,hwm=0;
    for(std::string line;std::getline(status,line);) {
        if(line.rfind("VmRSS:",0)==0) {rss=std::stoull(line.substr(6));++found;}
        if(line.rfind("VmHWM:",0)==0) {hwm=std::stoull(line.substr(6));++found;}
    }
    require(found==2,"Linux process memory fields are incomplete");
    const auto largest=std::max({rss,hwm,g_key_file_get_uint64(receipt,"memory","largestReportedKiB",nullptr)});
    g_key_file_set_uint64(receipt,phase,"rssKiB",rss);g_key_file_set_uint64(receipt,phase,"reportedVmHWMKiB",hwm);
    g_key_file_set_uint64(receipt,phase,"largestReportedKiB",largest);g_key_file_set_uint64(receipt,"memory","largestReportedKiB",largest);
}
void check_native_restore_style(GtkWindow *window,const std::filesystem::path &input,const std::filesystem::path &directory) {
    require(std::filesystem::create_directory(directory),"Supply a new restore-style directory");
    g_object_set(gtk_settings_get_default(),"gtk-enable-animations",FALSE,"gtk-cursor-blink",FALSE,nullptr);
    const auto source=native_line_input(input);auto *editor=mount(window,source);auto *view=editor_text_view(editor);editor_set_native_wrap(editor,GTK_WRAP_WORD_CHAR);
    const auto wait=[&](auto condition,const char *message) {const auto until=g_get_monotonic_time()+60*G_TIME_SPAN_SECOND;while(!condition() && g_get_monotonic_time()<until) {while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000);}require(condition(),message);};
    wait([&] {return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))==2 && GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-complete"))==2;},"Original native rows are not complete");
    capture_ready_frame(window,GTK_WIDGET(view),directory/"original.png");
    const auto first_row_end=[&] {
        const std::unique_ptr<PangoLayout,decltype(&g_object_unref)> layout(pango_layout_new(gtk_text_view_get_ltr_context(view)),g_object_unref);
        pango_layout_set_text(layout.get(),source.data(),int(source.size()));pango_layout_set_width(layout.get(),native_line_width(view)*PANGO_SCALE);
        pango_layout_set_wrap(layout.get(),PANGO_WRAP_WORD_CHAR);pango_layout_set_indent(layout.get(),gtk_text_view_get_indent(view)*PANGO_SCALE);
        const std::unique_ptr<PangoTabArray,decltype(&pango_tab_array_free)> tabs(gtk_text_view_get_tabs(view),pango_tab_array_free);pango_layout_set_tabs(layout.get(),tabs.get());
        const auto *line=pango_layout_get_line_readonly(layout.get(),0);require(line && line->start_index==0 && line->length>0,"Independent first native row is unavailable");return unsigned(g_utf8_strlen(source.data(),line->length));
    };
    const auto original_end=first_row_end();const auto count=GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(view),"hickory-test-native-restore-reuses"));
    auto *buffer=gtk_text_view_get_buffer(view);gtk_text_buffer_begin_user_action(buffer);g_signal_emit_by_name(view,"insert-at-cursor","Z");gtk_text_buffer_end_user_action(buffer);check_text(editor,"Z"+source);
    const int indent=gtk_text_view_get_indent(view);gtk_text_view_set_indent(view,indent+13);
    require(gtk_widget_activate_action(GTK_WIDGET(view),"text.undo",nullptr),"Styled Undo is unavailable");check_text(editor,source);
    require(GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(view),"hickory-test-native-restore-reuses"))==count,"Undo reused a layout for a different native style");
    const auto selected=editor_source_selection(editor).value();require(selected.anchor==0 && selected.caret==0,"Styled Undo lost its source caret");
    wait([&] {return GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))==2 && GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-complete"))==2;},"Changed-style rows did not recover");
    const auto changed_end=first_row_end();require(changed_end<original_end,"Indent did not produce a distinguishable native row");
    auto *text=GTK_ACCESSIBLE_TEXT(view);auto *api=GTK_ACCESSIBLE_TEXT_GET_IFACE(text);unsigned first=0,last=0;
    wait([&] {auto *bytes=api->get_contents_at(text,0,GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE,&first,&last);if(!bytes)return false;
        gsize size=0;const auto *data=g_bytes_get_data(bytes,&size);const auto expected=size_t(g_utf8_offset_to_pointer(source.data(),changed_end)-source.data());
        const bool equal=first==0 && last==changed_end && size==expected && std::memcmp(data,source.data(),size)==0;g_bytes_unref(bytes);require(equal,"Changed-style LINE disagrees with the independent full Pango layout");return true;},"Changed-style accessible LINE did not recover");
    capture_ready_frame(window,GTK_WIDGET(view),directory/"changed.png");check_text(editor,source);
    GWeakRef weak;g_weak_ref_init(&weak,view);gtk_window_set_child(window,nullptr);
    wait([&] {auto *alive=g_weak_ref_get(&weak);if(alive)g_object_unref(alive);return alive==nullptr;},"Changed-style restore retained the view");g_weak_ref_clear(&weak);
    std::ofstream receipt(directory/"style.ini");receipt<<"[style]\noriginalFirstRowEnd="<<original_end<<"\nchangedFirstRowEnd="<<changed_end<<"\nreuseRejected=true\nsourceSelectionExact=true\nlineBytesExact=true\nnativeViewReleased=true\n";require(bool(receipt),"Could not save changed-style receipt");
}
void measure_wrapped_input(GtkWindow *window, const std::filesystem::path &input, const std::filesystem::path &directory) {
    require(std::filesystem::create_directory(directory),"Supply a new wrapped input directory");
    g_object_set(gtk_settings_get_default(),"gtk-enable-animations",FALSE,"gtk-cursor-blink",FALSE,nullptr);
    const auto *interruption=g_getenv("HICKORY_TEST_WRAPPED_INTERRUPT");
    require(!interruption || std::string_view(interruption)=="cursor","Unknown wrapped input interruption");
    const std::unique_ptr<GKeyFile,decltype(&g_key_file_unref)> receipt(g_key_file_new(),g_key_file_unref);
    const auto save=[&] { require(g_key_file_save_to_file(receipt.get(),(directory/"input.ini").c_str(),nullptr),"Could not save wrapped input observations"); };
    const auto memory=[&](const std::string &phase) { record_native_process_memory(receipt.get(),phase.c_str());save(); };
    g_key_file_set_string(receipt.get(),"scope","memory","raw process VmRSS/VmHWM and largest reported value across samples; includes input, expected bytes, history, workers and renderer; not editor-only or per-phase peak memory");
    memory("beforeInput");const auto source=native_line_input(input);memory("inputLoaded");
    g_key_file_set_string(receipt.get(),"scope","input",native_line_sha256(source).c_str());
    g_key_file_set_string(receipt.get(),"scope","actions","native outer user action with insert-at-cursor and Undo API; not physical keys or system IME");
    g_key_file_set_string(receipt.get(),"scope","interruption",interruption ? interruption : "none");
    g_key_file_set_boolean(receipt.get(),"scope","animationsEnabled",FALSE);
    g_key_file_set_string(receipt.get(),"scope","paint","GTK after-paint plus valid view snapshot and onscreen mapped insertion mark; cursor blink disabled");
    const auto open=g_get_monotonic_time();auto *editor=mount(window,source);auto *view=editor_text_view(editor);editor_set_native_wrap(editor,GTK_WRAP_WORD_CHAR);
    auto *buffer=gtk_text_view_get_buffer(view);const auto length=hick_editor_utf16_length(editor_snapshot(editor));
    const auto target_at=[&](size_t byte) {
        while((static_cast<unsigned char>(source[byte])&0xc0)==0x80)--byte;
        size_t target=0;require(hick_editor_byte_to_utf16(editor_snapshot(editor),byte,&target)==HICK_EDITOR_OK,"Could not map wrapped input target");return target;
    };
    const auto quarter=target_at(source.size()/4),middle=target_at(source.size()/2);
    const auto caret_visible=[&](size_t target) {
        GtkTextIter at;gtk_text_buffer_get_iter_at_mark(buffer,&at,gtk_text_buffer_get_insert(buffer));
        require(editor_source_offset(editor,gtk_text_iter_get_offset(&at))==std::optional<size_t>(target),"Native insertion mark maps to another source offset");
        GdkRectangle cursor,weak,visible;gtk_text_view_get_cursor_locations(view,&at,&cursor,&weak);gtk_text_view_get_visible_rect(view,&visible);
        return cursor.height>0 && cursor.y+cursor.height>visible.y && cursor.y<visible.y+visible.height
            && cursor.x+std::max(1,cursor.width)>=visible.x && cursor.x<=visible.x+visible.width;
    };
    const auto require_visible_caret=[&](size_t target) { require(caret_visible(target),"Wrapped source caret is outside the painted native viewport"); };
    const auto paint_input=[&](size_t target,const std::filesystem::path &path) {
        const auto until=g_get_monotonic_time()+500*G_TIME_SPAN_MILLISECOND;
        auto *clock=gtk_widget_get_frame_clock(GTK_WIDGET(view));require(clock,"Wrapped input has no native frame clock");
        do {
            bool painted=false;const auto handler=g_signal_connect(clock,"after-paint",G_CALLBACK(+[](GdkFrameClock *,gpointer data) { *static_cast<bool *>(data)=true; }),&painted);
            gtk_widget_queue_draw(GTK_WIDGET(view));gdk_frame_clock_request_phase(clock,GDK_FRAME_CLOCK_PHASE_AFTER_PAINT);
            while(!painted && g_get_monotonic_time()<until) { while(g_main_context_iteration(nullptr,FALSE)){}if(!painted)g_usleep(1000); }
            g_signal_handler_disconnect(clock,handler);require(painted,"Wrapped native frame did not finish within its deadline");
            if(!capture_widget(window,GTK_WIDGET(view),path,true).empty() && caret_visible(target))return;
        }while(g_get_monotonic_time()<until);
        require(false,"Wrapped caret did not become visible within 500 ms");
    };
    const auto ready=[&] {
        const auto until=g_get_monotonic_time()+60*G_TIME_SPAN_SECOND;
        while(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))!=2 && g_get_monotonic_time()<until) { while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000); }
        require(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))==2 && GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-complete"))==2,"Current native rows did not become complete");
    };
    const auto reading=[&] {
        GdkRectangle visible,glyph;GtkTextIter at;gtk_text_view_get_visible_rect(view,&visible);
        gtk_text_view_get_iter_at_location(view,&at,visible.x,visible.y);gtk_text_view_get_iter_location(view,&at,&glyph);
        const auto offset=editor_source_offset(editor,gtk_text_iter_get_offset(&at));require(bool(offset),"Reading glyph has no source mapping");
        return std::tuple{*offset,visible.x-glyph.x,visible.y-glyph.y};
    };
    struct Pulse { gint64 last=g_get_monotonic_time(),maximum=0;guint timer=0;
        Pulse() { timer=g_timeout_add(5,+[](gpointer value)->gboolean { auto &p=*static_cast<Pulse *>(value);const auto now=g_get_monotonic_time();p.maximum=std::max(p.maximum,now-p.last);p.last=now;return G_SOURCE_CONTINUE; },this); }
        void stop() { if(timer)g_source_remove(std::exchange(timer,0));maximum=std::max(maximum,g_get_monotonic_time()-last); }
        ~Pulse() { if(timer)g_source_remove(timer); }
    };
    paint_input(0,directory/"opened.png");
    g_key_file_set_string(receipt.get(),"scope","nativeStyle",native_line_style(view).c_str());
    g_key_file_set_string(receipt.get(),"scope","pangoVersion",pango_version_string());
    const auto gtk_version=std::to_string(gtk_get_major_version())+"."+std::to_string(gtk_get_minor_version())+"."+std::to_string(gtk_get_micro_version());
    g_key_file_set_string(receipt.get(),"scope","gtkVersion",gtk_version.c_str());g_key_file_set_int64(receipt.get(),"timing","openToPaintUs",g_get_monotonic_time()-open);save();memory("firstPaint");
    for(const auto &[name,target]:std::vector<std::pair<std::string,size_t>>{{"head-pending",0},{"quarter-ready",quarter},{"middle-ready",middle},{"eof-ready",length}}) {
        if(g_getenv("HICKORY_EDITOR_TRACE_LAYOUT"))g_printerr("WRAPPED_INPUT_STAGE name=%s\n",name.c_str());
        if(target)ready();
        const auto seek=g_get_monotonic_time();require(editor_reveal(editor,target),"Could not reveal wrapped input target");
        paint_input(target,directory/(name+"-before.png"));g_key_file_set_int64(receipt.get(),name.c_str(),"seekToPaintUs",g_get_monotonic_time()-seek);
        if(!target)require(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))==1,"Head input did not exercise pending native rows");
        require_visible_caret(target);g_key_file_set_uint64(receipt.get(),name.c_str(),"targetUtf16",target);
        const auto before_reading=reading();const auto selected=editor_source_selection(editor).value();require(selected.anchor==target && selected.caret==target,"Reveal lost wrapped source selection");
        const std::unique_ptr<HickEditorSnapshot,decltype(&hick_editor_release)> revision(hick_editor_preview_replace(editor_snapshot(editor),0,0,nullptr,0),hick_editor_release);
        HickEditorRange range;require(hick_editor_utf8_range(revision.get(),target,target,&range)==HICK_EDITOR_OK,"Could not map wrapped insertion byte");auto expected=source;expected.insert(range.start,"Z");
        for(const bool undo:{false,true}) {
            if(undo && interruption && name=="quarter-ready") {
                require(editor_reveal(editor,target+1),"Could not refresh edited source before fallback Undo");
                ready();paint_input(target+1,directory/(name+"-edited-refresh.png"));
                g_key_file_set_boolean(receipt.get(),name.c_str(),"editedRowsCompleteBeforeUndo",TRUE);save();
            }
            const auto group=name+(undo ? "-undo" : "-type");Pulse pulse;const auto began=g_get_monotonic_time();
            if(undo)require(gtk_widget_activate_action(GTK_WIDGET(view),"text.undo",nullptr),"Wrapped input Undo is unavailable");
            else {
                gtk_text_buffer_begin_user_action(buffer);g_signal_emit_by_name(view,"insert-at-cursor","Z");
                require(hick_editor_snapshot_matches(revision.get(),editor_snapshot(editor)),"Typing published source before its outer native action ended");
                gtk_text_buffer_end_user_action(buffer);
            }
            g_key_file_set_int64(receipt.get(),group.c_str(),"dispatchUs",g_get_monotonic_time()-began);
            paint_input(target+(!undo),directory/(group+".png"));pulse.stop();
            g_key_file_set_int64(receipt.get(),group.c_str(),"throughPaintUs",g_get_monotonic_time()-began);
            g_key_file_set_int64(receipt.get(),group.c_str(),"heartbeatMaxGapUs",pulse.maximum);
            g_key_file_set_uint64(receipt.get(),group.c_str(),"mountedNativeScalars",gtk_text_buffer_get_char_count(buffer));memory(group);
            check_text(editor,undo ? source : expected);const auto after=editor_source_selection(editor).value();
            require(after.anchor==target+(!undo) && after.caret==target+(!undo),"Wrapped input or Undo lost authored source selection");
            require_visible_caret(target+(!undo));
            require(gtk_text_buffer_get_char_count(buffer)<32768,"Wrapped input mounted unbounded native text");
        }
        const auto caret_y=[&] { GtkTextIter at;GdkRectangle cursor,visible;gtk_text_buffer_get_iter_at_mark(buffer,&at,gtk_text_buffer_get_insert(buffer));gtk_text_view_get_cursor_locations(view,&at,&cursor,nullptr);gtk_text_view_get_visible_rect(view,&visible);return cursor.y-visible.y; };
        size_t final_target=target;std::optional<int> interrupted_y;
        if(interruption && name=="quarter-ready") {
            require(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(view),"hickory-test-native-result"))==1,"Cursor interruption did not exercise pending native rows");
            g_signal_emit_by_name(view,"move-cursor",GTK_MOVEMENT_LOGICAL_POSITIONS,1,FALSE);
            const auto moved=editor_source_selection(editor).value();require(moved.anchor==moved.caret && moved.caret>target,"Native cursor interruption did not move forward");final_target=moved.caret;
            paint_input(final_target,directory/(name+"-interrupted.png"));interrupted_y=caret_y();
            g_key_file_set_int64(receipt.get(),name.c_str(),"interruptedCaretY",*interrupted_y);
        }
        const auto rows_wait=g_get_monotonic_time();ready();g_key_file_set_int64(receipt.get(),name.c_str(),"rowWaitAfterUndoUs",g_get_monotonic_time()-rows_wait);paint_input(final_target,directory/(name+"-settled.png"));const auto after_reading=reading();
        check_text(editor,source);const auto settled=editor_source_selection(editor).value();require(settled.anchor==final_target && settled.caret==final_target,"Late rows changed the latest source selection");
        g_key_file_set_uint64(receipt.get(),name.c_str(),"readingBeforeSource",std::get<0>(before_reading));g_key_file_set_uint64(receipt.get(),name.c_str(),"readingAfterSource",std::get<0>(after_reading));
        g_key_file_set_int64(receipt.get(),name.c_str(),"readingBeforeInsetY",std::get<2>(before_reading));g_key_file_set_int64(receipt.get(),name.c_str(),"readingAfterInsetY",std::get<2>(after_reading));
        g_key_file_set_int64(receipt.get(),name.c_str(),"readingBeforeInsetX",std::get<1>(before_reading));g_key_file_set_int64(receipt.get(),name.c_str(),"readingAfterInsetX",std::get<1>(after_reading));
        require_visible_caret(final_target);g_key_file_set_boolean(receipt.get(),name.c_str(),"readingExact",before_reading==after_reading);save();
        if(interrupted_y) {
            g_key_file_set_int64(receipt.get(),name.c_str(),"settledCaretY",caret_y());save();
            require(caret_y()==*interrupted_y,"Late rows restored an obsolete checkpoint over cursor input");
        } else require(before_reading==after_reading,"Wrapped edit/Undo or row arrival changed the source reading position");
        memory(name+"-settled");
    }
    GWeakRef weak;g_weak_ref_init(&weak,view);gtk_window_set_child(window,nullptr);const auto until=g_get_monotonic_time()+G_TIME_SPAN_SECOND;
    do {while(g_main_context_iteration(nullptr,FALSE)){}g_usleep(1000);}while(g_get_monotonic_time()<until);
    auto *alive=g_weak_ref_get(&weak);const bool released=alive==nullptr;if(alive)g_object_unref(alive);g_weak_ref_clear(&weak);require(released,"Wrapped input retained the native view");
    g_key_file_set_boolean(receipt.get(),"result","sourceSelectionReadingAndRelease",TRUE);memory("afterClose");
}
#endif
int main(int argc, char **argv) {
    g_set_prgname(argv[0]);
    if(argc==4 && std::string_view(argv[1])=="--native-restore-style-only") {
        try {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
            require(gtk_init_check(),"GTK could not open a display");auto *window=GTK_WINDOW(gtk_window_new());gtk_window_set_default_size(window,560,216);
            check_native_restore_style(window,argv[2],argv[3]);gtk_window_destroy(window);return 0;
#else
            throw std::runtime_error("Restore-style replay requires Linux GTK 4.22+");
#endif
        } catch(const std::exception &error) {std::cerr<<error.what()<<"\n";return 1;}
    }
    if(argc==4 && std::string_view(argv[1])=="--measure-wrapped-input") {
        try {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
            require(gtk_init_check(),"GTK could not open a display");auto *window=GTK_WINDOW(gtk_window_new());gtk_window_set_default_size(window,560,216);
            measure_wrapped_input(window,argv[2],argv[3]);gtk_window_destroy(window);return 0;
#else
            throw std::runtime_error("Wrapped input replay requires Linux GTK 4.22+");
#endif
        } catch(const std::exception &error) { std::cerr<<error.what()<<"\n";return 1; }
    }
    if (argc == 4 && std::string_view(argv[1]) == "--measure-accessible-cache") {
        try {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            measure_accessible_cache(window, argv[2], argv[3]);
            gtk_window_destroy(window); return 0;
        } catch (const std::exception &error) { std::cerr << error.what() << "\n"; return 1; }
    }
    try {
        if (argc==3 && std::string_view(argv[1])=="--native-row-reveal-only") {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
            require(gtk_init_check(),"GTK could not open a display");auto *window=GTK_WINDOW(gtk_window_new());gtk_window_set_default_size(window,560,216);
            check_native_row_reveal(window,argv[2]);gtk_window_destroy(window);return 0;
#else
            throw std::runtime_error("Native reveal replay requires Linux GTK 4.22+");
#endif
        }
        if (argc==3 && std::string_view(argv[1])=="--accessible-prefix-only") {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
            require(gtk_init_check(),"GTK could not open a display");check_accessible_prefix_reads(argv[2]);return 0;
#else
            throw std::runtime_error("Prefix read replay requires Linux GTK 4.22+");
#endif
        }
        if (argc==5 && std::string_view(argv[1])=="--cancel-native-rows") {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
            require(gtk_init_check(),"GTK could not open a display");auto *window=GTK_WINDOW(gtk_window_new());gtk_window_set_default_size(window,560,216);
            check_native_row_cancellation(window,argv[2],argv[3],argv[4]);gtk_window_destroy(window);return 0;
#else
            throw std::runtime_error("Native row cancellation replay requires Linux GTK 4.22+");
#endif
        }
        if (argc==5 && std::string_view(argv[1])=="--cancel-accessible-rows") {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
            require(gtk_init_check(),"GTK could not open a display");auto *window=GTK_WINDOW(gtk_window_new());gtk_window_set_default_size(window,560,216);
            check_accessible_row_cancellation(window,argv[2],argv[3],argv[4]);gtk_window_destroy(window);return 0;
#else
            throw std::runtime_error("Row cancellation replay requires Linux GTK 4.22+");
#endif
        }
        if ((argc==4 && std::string_view(argv[1])=="--accessible-row-oracle")
            || (argc==5 && std::string_view(argv[1])=="--measure-accessible-rows")) {
#if GTK_CHECK_VERSION(4, 22, 0) && defined(__linux__)
            require(gtk_init_check(),"GTK could not open a display");auto *window=GTK_WINDOW(gtk_window_new());gtk_window_set_default_size(window,560,216);
            if(argc==4) write_native_line_oracle(window,argv[2],argv[3]);else measure_accessible_rows(window,argv[2],argv[3],argv[4]);
            gtk_window_destroy(window);return 0;
#else
            throw std::runtime_error("Accessible LINE measurement requires Linux GTK 4.22+");
#endif
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--wrapped-middle-only"
            || std::string_view(argv[1]) == "--wrapped-middle-prefix-edits-only"
            || std::string_view(argv[1]) == "--wrapped-periodic-middle-only")) {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_wrapped_middle(window, argv[2], std::string_view(argv[1]) != "--wrapped-middle-only", std::string_view(argv[1]) == "--wrapped-periodic-middle-only"); gtk_window_destroy(window); return 0;
        }
        if (argc == 6 && std::string_view(argv[1]) == "--ime-room-client")
            return service_ime_client(argv[2], argv[3], argv[4], static_cast<uint32_t>(std::stoul(argv[5])));
        if (argc == 4 && std::string_view(argv[1]) == "--accessibility-language-cancel") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_language_cancel(window, argv[2], argv[3]);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--accessibility-logical-close") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_logical_close(window, argv[2], argv[3]);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--accessibility-live-cache") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_live_cache(window, argv[2], argv[3]);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--ime-client")
            return service_ime_client(argv[2], argv[3]);
        if (argc == 4 && std::string_view(argv[1]) == "--accessibility-index-lifecycle") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 320, 216);
            check_accessible_index_lifecycle(window, argv[2], argv[3]);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--capture-readiness-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new capture readiness directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 320, 216);
            check_capture_readiness(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--ime-lifecycle-only") {
            require(gtk_init_check(), "GTK could not open a display");
            auto* window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 320, 216);
            check_ime_lifecycle(window);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--document-coordinates-only") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 800, 500);
            check_document_coordinates(window); check_document_coordinate_notifications(window);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--plain-atomic-actions") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 320, 216);
            check_plain_atomic_actions(window, argv[2]); gtk_window_destroy(window); return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--plain-only") {
#if !defined(HICK_EDITOR_GTK_MARKDOWN) && !defined(HICK_EDITOR_GTK_COLLABORATION)
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 640, 360);
            check_plain_editor(window);
            gtk_window_destroy(window);
            return 0;
#else
            throw std::runtime_error("The plain replay requires Markdown and collaboration disabled");
#endif
        }
        if (argc == 3 && std::string_view(argv[1]) == "--primary-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK PRIMARY capture directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 500, 200);
            check_primary_gestures(window, directory);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--paragraph-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK paragraph capture directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 300, 500);
            check_prose_paragraphs(window, directory);
            gtk_window_set_default_size(window, 560, 216);
            check_paragraph_reading(window, directory);
#ifdef HICK_EDITOR_GTK_COLLABORATION
            gtk_window_set_default_size(window, 560, 216);
            const auto replicas = directory / "replicas";
            require(std::filesystem::create_directory(replicas), "Could not create paragraph peer captures");
            check_paragraph_reading(window, replicas, true);
#endif
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--prose-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK prose capture directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 190, 700);
            check_balanced_prose(window, directory);
            gtk_window_set_default_size(window, 560, 216);
            check_wrap_reading_position(window, true);
            check_composition(window, true);
#ifdef HICK_EDITOR_GTK_COLLABORATION
            check_balanced_prose_replicas(window);
#endif
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--accessibility-granularity-only"
            || std::string_view(argv[1]) == "--accessibility-boundary-corpus-only"
            || std::string_view(argv[1]) == "--accessibility-logical-only"
            || std::string_view(argv[1]) == "--accessibility-unwrapped-only"
            || std::string_view(argv[1]) == "--accessibility-cursor-gaps-only"
            || std::string_view(argv[1]) == "--accessibility-cursor-sparse-only"
            || std::string_view(argv[1]) == "--accessibility-separator-logical-only"
            || std::string_view(argv[1]) == "--accessibility-separator-rows-only"
            || std::string_view(argv[1]) == "--accessibility-separator-rows-unwrapped-only")) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new granularity directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_granularity(window, directory, std::string_view(argv[1]) == "--accessibility-boundary-corpus-only",
                std::string_view(argv[1]) == "--accessibility-logical-only"
                    || std::string_view(argv[1]) == "--accessibility-cursor-gaps-only"
                    || std::string_view(argv[1]) == "--accessibility-cursor-sparse-only"
                    || std::string_view(argv[1]) == "--accessibility-separator-logical-only",
                std::string_view(argv[1]) == "--accessibility-unwrapped-only"
                    || std::string_view(argv[1]) == "--accessibility-separator-rows-unwrapped-only",
                std::string_view(argv[1]) == "--accessibility-separator-logical-only"
                    || std::string_view(argv[1]) == "--accessibility-separator-rows-only"
                    || std::string_view(argv[1]) == "--accessibility-separator-rows-unwrapped-only",
                std::string_view(argv[1]) == "--accessibility-cursor-sparse-only" ? 2
                    : std::string_view(argv[1]) == "--accessibility-cursor-gaps-only" ? 1 : 0);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--accessibility-attributes-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new attribute directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_attributes(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--accessibility-window-only"
            || std::string_view(argv[1]) == "--accessibility-multiline-only"
            || std::string_view(argv[1]) == "--eof-alignment-only")) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new accessible window directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_accessible_window(window, directory, std::string_view(argv[1]) != "--accessibility-window-only",
                std::string_view(argv[1]) == "--eof-alignment-only");
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--accessibility-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK accessibility directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 560, 216);
            check_accessible_text(window, directory);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--horizontal-source-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK horizontal-source directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 800, 500);
            check_horizontal_source(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 4 && (std::string_view(argv[1]) == "--benchmark" || std::string_view(argv[1]) == "--benchmark-wheel")) {
            benchmark_gtk(argv[2], argv[3], std::string_view(argv[1]) == "--benchmark-wheel");
            return 0;
        }
#ifdef HICK_EDITOR_GTK_COLLABORATION
        if (argc == 3 && std::string_view(argv[1]) == "--composing-replicas-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new composing-replicas directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_composing_replicas(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--replicas-only") {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 800, 500);
            check_collaboration(window);
            check_selection_island(window);
            gtk_window_destroy(window);
            return 0;
        }
#endif
        if (argc == 2 && std::string_view(argv[1]) == "--code-wrap-only") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 360, 216);
            check_code_wrap(window);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--wrap-only") {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 560, 216);
            check_native_wrap(window);
            check_wrapped_window_edges(window);
            check_wrap_reading_position(window);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 4 && (std::string_view(argv[1]) == "--wrapped-eof-context-only"
            || std::string_view(argv[1]) == "--wrapped-eof-raster-only"
            || std::string_view(argv[1]) == "--wrapped-eof-physical-raster-only")) {
            const bool physical_raster = std::string_view(argv[1]) == "--wrapped-eof-physical-raster-only";
            const bool raster_required = physical_raster || std::string_view(argv[1]) == "--wrapped-eof-raster-only";
            const std::string_view context = argv[2];
            require(context == "ltr" || context == "rtl" || context == "override" || context == "override-pop"
                || context == "override-nested" || context == "override-rtl" || context == "override-isolate"
                || context == "isolate-rtl" || context == "isolate-nested" || context == "isolate-pop" || context == "fsi-ltr"
                || context == "fsi-rtl" || context == "fsi-skip" || context == "overflow" || context == "overflow-pop"
                || context == "overflow-isolate-pop" || context == "overflow-neutral-isolate-pop" || context == "overflow-isolate-post" || context == "overflow-unwind" || context == "overflow-budget" || context == "implicit-digits"
                || context == "implicit-aligned" || context == "implicit-isolate" || context == "implicit-latin" || context == "implicit-bracket" || context == "implicit-bracket-nested" || context == "implicit-bracket-unicode" || context == "implicit-bracket-closed" || context == "implicit-bracket-numbers" || context == "implicit-bracket-preceding-number", "Unknown EOF context case");
            const auto directory = std::filesystem::path(argv[3]);
            require(std::filesystem::create_directory(directory), "Supply a new EOF context directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_pointer_vertical(window, directory, true, true, false, false, false, false, true, true, context, raster_required, physical_raster);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--wrapped-eof-geometry-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new EOF geometry directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_pointer_vertical(window, directory, true, true, false, false, false, false, true, true);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--pointer-word-backward-only"
            || std::string_view(argv[1]) == "--pointer-word-oversized-backward-only")) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new backward-word directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_pointer_vertical(window, directory, std::string_view(argv[1]) == "--pointer-word-oversized-backward-only",
                true, false, false, false, false, true);
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--primary-reader") {
            require(gtk_init_check(), "PRIMARY reader could not open a display");
            auto *window = gtk_window_new();
            const auto text = clipboard_text(window, true);
            require(g_file_set_contents(argv[2], text.data(), text.size(), nullptr), "Could not retain independent PRIMARY bytes");
            gtk_window_destroy(GTK_WINDOW(window)); return 0;
        }
        if (argc == 4 && std::string_view(argv[1]) == "--primary-export-case") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new PRIMARY profile directory");
            require(gtk_init_check(), "PRIMARY profile could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_primary_export(window, directory, argv[3]); gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--primary-export-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new PRIMARY export directory");
            require(gtk_init_check(), "GTK could not open a display");
            bool passed = true;
            for (bool wide : {false, true}) for (bool embedded : {false, true}) for (bool read_only : {false, true}) {
                const auto profile = std::string(wide ? "wide-" : "rows-") + (embedded ? "embedded" : "stock") + (read_only ? "-readonly" : "-editable");
                passed = read_primary_process(directory / profile, profile) && passed;
            }
            require(passed, "A PRIMARY export profile failed; inspect its retained receipts");
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--whole-selection-ime-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new whole-selection IME directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_whole_selection_ime(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--buffer-ends-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new buffer-end directory");
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, 560, 216);
            check_buffer_ends(window, directory); gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--pointer-vertical-only" || std::string_view(argv[1]) == "--pointer-wrapped-line-only"
            || std::string_view(argv[1]) == "--pointer-vertical-fast-only" || std::string_view(argv[1]) == "--pointer-wrapped-line-fast-only"
            || std::string_view(argv[1]) == "--pointer-code-fast-only" || std::string_view(argv[1]) == "--pointer-prose-fast-only" || (std::string_view(argv[1]) == "--pointer-prose-late-only" || std::string_view(argv[1]) == "--pointer-prose-continuous-only"))) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK vertical-pointer directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new()); gtk_window_set_default_size(window, (std::string_view(argv[1]) == "--pointer-prose-fast-only" || (std::string_view(argv[1]) == "--pointer-prose-late-only" || std::string_view(argv[1]) == "--pointer-prose-continuous-only")) ? 150 : 560, 216);
            const std::string_view mode(argv[1]);
            check_pointer_vertical(window, directory, mode == "--pointer-wrapped-line-only" || mode == "--pointer-wrapped-line-fast-only",
                mode == "--pointer-vertical-fast-only" || mode == "--pointer-wrapped-line-fast-only" || mode == "--pointer-code-fast-only"
                    || mode == "--pointer-prose-fast-only" || (mode == "--pointer-prose-late-only" || mode == "--pointer-prose-continuous-only"),
                mode == "--pointer-code-fast-only", mode == "--pointer-prose-fast-only" || (mode == "--pointer-prose-late-only" || mode == "--pointer-prose-continuous-only"),
                (mode == "--pointer-prose-late-only" || mode == "--pointer-prose-continuous-only"), mode == "--pointer-prose-continuous-only");
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--pointer-window-only" || std::string_view(argv[1]) == "--pointer-window-rounded-only")) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK pointer-window directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 560, 216);
            check_pointer_windows(window, directory, std::string_view(argv[1]) == "--pointer-window-rounded-only");
            gtk_window_destroy(window); return 0;
        }
        if (argc == 3 && (std::string_view(argv[1]) == "--pointer-only" || std::string_view(argv[1]) == "--pointer-word-only")) {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK pointer directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 560, 216);
            check_pointer_parity(window, directory, std::string_view(argv[1]) == "--pointer-word-only"); gtk_window_destroy(window); return 0;
        }
        if ((argc == 2 || argc == 3) && std::string_view(argv[1]) == "--native-parity-only") {
            const auto directory = argc == 3 ? std::filesystem::path(argv[2]) : std::filesystem::path{};
            if (!directory.empty())
                require(std::filesystem::create_directory(directory), "Supply a new GTK capture directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, "gtk-cursor-blink", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 560, 216);
            check_native_action_parity(window, directory);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 3 && std::string_view(argv[1]) == "--find-only") {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 800, 500);
            check_find(window, argv[2]);
#ifdef HICK_EDITOR_GTK_COLLABORATION
            check_replica_find(window);
#endif
            gtk_window_destroy(window);
            return 0;
        }
#ifdef HICK_EDITOR_GTK_MARKDOWN
        if ((argc == 3 || argc == 5) && std::string_view(argv[1]) == "--rich-prose-only") {
            const auto directory = std::filesystem::path(argv[2]);
            require(std::filesystem::create_directory(directory), "Supply a new GTK rich prose capture directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 300, 280);
            check_rich_prose(window, directory, argc == 5 ? argv[3] : nullptr, argc == 5 ? argv[4] : nullptr);
            gtk_window_destroy(window);
            return 0;
        }
        const bool opening_rich = (argc == 3 || argc == 4) && std::string_view(argv[1]) == "--opening-markdown-only";
        const bool opening_x11 = argc == 6 && std::string_view(argv[1]) == "--opening-markdown-x11";
        const bool opening_math = argc == 6 && (std::string_view(argv[1]) == "--opening-markdown-mathjax" || opening_x11);
        if (opening_rich || opening_math || (argc == 2 && std::string_view(argv[1]) == "--rich-only")) {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 800, 500);
            if (opening_rich || opening_math) {
                const auto directory = argc >= 4 ? std::filesystem::path(argv[3]) : std::filesystem::path{};
                require(directory.empty() || std::filesystem::create_directory(directory), "Supply a new staged GTK opening directory");
                check_opening_rich(window, argv[2], directory, opening_math ? argv[4] : nullptr, opening_math ? argv[5] : nullptr, opening_x11);
            } else {
                check_tables(window);
                check_equations(window);
                check_dense_wrapped_equations(window);
            }
            gtk_window_destroy(window);
            return 0;
        }
#endif
        if (argc == 2 && std::string_view(argv[1]) == "--composition-only") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 640, 360);
            check_composition(window);
            gtk_window_destroy(window);
            return 0;
        }
        if (argc == 2 && std::string_view(argv[1]) == "--large-input-only") {
            require(gtk_init_check(), "GTK could not open a display");
            auto *window = GTK_WINDOW(gtk_window_new());
            gtk_window_set_default_size(window, 800, 500);
            check_large_input(window);
            gtk_window_destroy(window);
            return 0;
        }
#ifdef HICK_EDITOR_GTK_ROOMS
        if (argc == 5 && std::string_view(argv[1]) == "--room-process") {
            require(std::string_view(argv[2]) == "first" || std::string_view(argv[2]) == "second",
                    "Supply first or second as the independent room actor");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            check_room_process(std::string_view(argv[2]) == "first", argv[3], argv[4]);
            return 0;
        }
        if (argc == 5 && std::string_view(argv[1]) == "--whole-composing-room-only") {
            const auto directory = std::filesystem::path(argv[3]);
            require(std::filesystem::create_directory(directory), "Supply a new whole-composition room directory");
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            check_whole_composing_room(argv[2], directory, argv[4]); return 0;
        }
        const bool direct_room = argc == 3 && std::string_view(argv[1]) == "--room-only";
        const bool dropped_room = argc == 5 && std::string_view(argv[1]) == "--room-drop-only";
        if (direct_room || dropped_room) {
            require(gtk_init_check(), "GTK could not open a display");
            g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
            if (dropped_room)
                check_live_room(argv[2], argv[3], argv[4]);
            else
                check_live_room(argv[2]);
            return 0;
        }
#endif
        require(argc == 2 || argc == 4, "Supply the .NET demo README, optionally followed by Node and MathJax helper paths");
        require(gtk_init_check(), "GTK could not open a display");
        g_object_set(gtk_settings_get_default(), "gtk-enable-animations", FALSE, nullptr);
        auto *window = GTK_WINDOW(gtk_window_new());
        gtk_window_set_default_size(window, 800, 500);

        check_scrolling(window, false);
        check_scrolling(window, true);
        check_native_wrap(window);
#ifdef HICK_EDITOR_GTK_COLLABORATION
        check_collaboration(window);
#endif
#ifdef HICK_EDITOR_GTK_MARKDOWN
        check_tables(window);
        check_equations(window);
        check_dense_wrapped_equations(window);
        if (argc == 4)
            check_mathjax(window, argv[2], argv[3]);
#endif
        auto *small = mount(window, "😀a\r\nbbbb\r\n");
        require(!editor_reveal(small, 1), "Accepted the middle of a surrogate pair");
        require(!editor_reveal(small, 4), "Accepted the middle of CRLF");
        require(editor_reveal(small, 6), "Could not reveal a repeated character");
        g_signal_emit_by_name(editor_text_view(small), "insert-at-cursor", "X\n");
        check_text(small, "😀a\r\nbX\r\nbbb\r\n");
        GtkTextIter first, end;
        gtk_text_buffer_get_iter_at_offset(native(small), &first, 2);
        gtk_text_buffer_get_iter_at_offset(native(small), &end, 3);
        gtk_text_buffer_delete(native(small), &first, &end);
        check_text(small, "😀abX\r\nbbb\r\n");
        auto *view = GTK_WIDGET(editor_text_view(small));
        require(gtk_widget_activate_action(view, "text.undo", nullptr), "Native undo was unavailable");
        check_text(small, "😀a\r\nbX\r\nbbb\r\n");
        require(gtk_widget_activate_action(view, "text.redo", nullptr), "Native redo was unavailable");
        check_text(small, "😀abX\r\nbbb\r\n");

        gtk_text_buffer_get_iter_at_offset(native(small), &first, 3);
        gtk_text_buffer_get_iter_at_offset(native(small), &end, 2);
        gtk_text_buffer_select_range(native(small), &end, &first);
        gtk_text_buffer_begin_user_action(native(small));
        gtk_text_buffer_delete_selection(native(small), TRUE, TRUE);
        gtk_text_buffer_insert_at_cursor(native(small), "qr", 2);
        gtk_text_buffer_end_user_action(native(small));
        check_text(small, "😀aqrX\r\nbbb\r\n");
        gtk_widget_activate_action(view, "text.undo", nullptr);
        check_text(small, "😀abX\r\nbbb\r\n");
        gtk_text_buffer_get_iter_at_mark(native(small), &first, gtk_text_buffer_get_insert(native(small)));
        gtk_text_buffer_get_iter_at_mark(native(small), &end, gtk_text_buffer_get_selection_bound(native(small)));
        require(gtk_text_iter_get_offset(&first) == 2 && gtk_text_iter_get_offset(&end) == 3,
                "Undo did not restore the directed selection");
        gtk_text_buffer_begin_user_action(native(small));
        gtk_text_buffer_delete_selection(native(small), TRUE, TRUE);
        const std::string oversized(32769, 'x');
        gtk_text_buffer_insert_at_cursor(native(small), oversized.data(), oversized.size());
        gtk_text_buffer_end_user_action(native(small));
        check_text(small, "😀abX\r\nbbb\r\n");
        gtk_widget_activate_action(view, "text.redo", nullptr);
        check_text(small, "😀aqrX\r\nbbb\r\n");
        gtk_text_view_set_editable(editor_text_view(small), FALSE);
        gtk_widget_activate_action(view, "text.undo", nullptr);
        check_text(small, "😀aqrX\r\nbbb\r\n");
        gtk_text_view_set_editable(editor_text_view(small), TRUE);
        gtk_widget_activate_action(view, "text.undo", nullptr);
        check_text(small, "😀abX\r\nbbb\r\n");
        g_signal_emit_by_name(editor_text_view(small), "select-all", TRUE);
        g_signal_emit_by_name(editor_text_view(small), "copy-clipboard");
        require(clipboard_text(small) == "😀abX\r\nbbb\r\n", "Clipboard lost authored CRLF");
        g_signal_emit_by_name(editor_text_view(small), "select-all", FALSE);
        g_signal_emit_by_name(editor_text_view(small), "paste-clipboard");
        gtk_text_buffer_get_iter_at_offset(native(small), &first, 1);
        gtk_text_buffer_place_cursor(native(small), &first);
        require(clipboard_text(small) == "😀abX\r\nbbb\r\n", "Could not drain the clipboard read");
        check_text(small, "😀abX\r\nbbb\r\n");
        g_signal_emit_by_name(editor_text_view(small), "paste-clipboard");

        const std::string with_nul("a\0b\n", 4);
        auto *nul = mount(window, with_nul);
        g_signal_emit_by_name(editor_text_view(nul), "select-all", TRUE);
        g_signal_emit_by_name(editor_text_view(nul), "cut-clipboard");
        check_text(nul, with_nul);
        require(clipboard_text(nul) == "😀abX\r\nbbb\r\n", "Refused cut replaced the clipboard");

        const std::string long_line(70000, 'a');
        auto *long_editor = mount(window, long_line);
        require(editor_reveal(long_editor, long_line.size()), "Could not reveal the end of a long logical line");
        require(gtk_text_buffer_get_char_count(native(long_editor)) > 0 &&
                gtk_text_buffer_get_char_count(native(long_editor)) <= 32768,
                "Long-line navigation did not keep bounded context around the caret");
        g_signal_emit_by_name(editor_text_view(long_editor), "select-all", TRUE);
        g_signal_emit_by_name(editor_text_view(long_editor), "backspace");
        check_text(long_editor, "");

        std::ifstream fixture(argv[1], std::ios::binary);
        std::string document((std::istreambuf_iterator<char>(fixture)), {});
        require(!document.empty(), "The .NET fixture was empty");
        std::string large;
        for (int index = 0; index < 128; ++index) {
            large += document;
            large += '\n';
        }
        large += "GTK workload end";
        auto *editor = mount(window, large);
        auto *buffer = native(editor);
        require(gtk_text_buffer_get_char_count(buffer) <= 32768, "Initial window exceeded its budget");
        const auto length = hick_editor_utf16_length(editor_snapshot(editor));
        gtk_adjustment_set_value(editor_source_rows(editor),
                                 hick_editor_line_count(editor_snapshot(editor)) - 1);
        require(gtk_text_buffer_get_char_count(buffer) <= 32768, "Tail window exceeded its budget");
        require(editor_reveal(editor, length), "Could not navigate to the end of the large source");
        g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "!");
        check_text(editor, large + "!");
        auto *large_view = GTK_WIDGET(editor_text_view(editor));
        require(editor_reveal(editor, 0), "Could not return to the head of the large source");
        gtk_widget_activate_action(large_view, "text.undo", nullptr);
        check_text(editor, large);
        require(gtk_adjustment_get_value(editor_source_rows(editor)) ==
                    hick_editor_line_count(editor_snapshot(editor)) - 1,
                "Undo did not remount the source row where the edit happened");
        gtk_widget_activate_action(large_view, "text.redo", nullptr);
        check_text(editor, large + "!");
        gtk_widget_activate_action(large_view, "text.undo", nullptr);
        g_signal_emit_by_name(editor_text_view(editor), "insert-at-cursor", "?");
        gtk_widget_activate_action(large_view, "text.redo", nullptr);
        check_text(editor, large + "?");
        require(editor_reveal(editor, 0), "Could not return to the head for Select All");
        gtk_widget_activate_action(large_view, "selection.select-all", nullptr);
        gtk_adjustment_set_value(editor_source_rows(editor),
                                 hick_editor_line_count(editor_snapshot(editor)) - 1);
        const auto selected_row = gtk_adjustment_get_value(editor_source_rows(editor));
        require(gtk_text_buffer_get_char_count(buffer) <= 32768, "Select All mounted too much source");
        g_signal_emit_by_name(editor_text_view(editor), "cut-clipboard");
        check_text(editor, "");
        require(clipboard_text(editor) == large + "?", "Cut copied only the mounted source window");
        g_signal_emit_by_name(editor_text_view(editor), "paste-clipboard");
        await_text(editor, large + "?");
        require(gtk_text_buffer_get_char_count(buffer) <= 32768, "Paste mounted too much source");
        gtk_widget_activate_action(large_view, "text.undo", nullptr);
        check_text(editor, "");
        gtk_widget_activate_action(large_view, "text.undo", nullptr);
        check_text(editor, large + "?");
        require(gtk_adjustment_get_value(editor_source_rows(editor)) == selected_row,
                "Undo moved away from the selected source row");
        g_signal_emit_by_name(editor_text_view(editor), "backspace");
        check_text(editor, "");
        gtk_widget_activate_action(large_view, "text.undo", nullptr);
        check_text(editor, large + "?");
        std::cout << "Edited and replayed history on " << large.size() << " source bytes with "
                  << gtk_text_buffer_get_char_count(buffer) << " GTK characters mounted at the tail\n";
        gtk_window_destroy(window);
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
