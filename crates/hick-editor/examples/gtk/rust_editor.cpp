#include "rust_editor.hpp"
#include <pango/pangocairo.h>
#include <fribidi/fribidi.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <map>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <tuple>
#include <vector>

namespace hick_editor::gtk4 {
class ProseEndings {
public:
    SharedSource source;
    std::vector<size_t> starts;
    struct Paragraph { size_t start, end, first_line, last_line; };
    std::vector<Paragraph> paragraphs;
    ProseEndings(SharedSource source, std::vector<size_t> starts, std::vector<Paragraph> paragraphs)
        : source(std::move(source)), starts(std::move(starts)), paragraphs(std::move(paragraphs)) {}
    const Paragraph *at(size_t offset) const {
        const auto after = std::upper_bound(paragraphs.begin(), paragraphs.end(), offset,
            [](size_t at, const Paragraph &paragraph) { return at < paragraph.start; });
        if (after == paragraphs.begin()) return nullptr;
        const auto &paragraph = *std::prev(after);
        return offset < paragraph.end ? &paragraph : nullptr;
    }
};
namespace {

constexpr size_t window_rows = 192;
constexpr size_t overscan_rows = 24;
constexpr size_t window_units = 32768;
constexpr size_t initial_units = 24576;
constexpr char owner_key[] = "hick-editor-gtk";

const uint8_t *bytes(std::string_view value) {
    return reinterpret_cast<const uint8_t *>(value.data());
}

size_t utf16_units(std::string_view text) {
    size_t count = 0;
    for (size_t index = 0; index < text.size();) {
        const auto *at = text.data() + index;
        count += g_utf8_get_char(at) > 0xffff ? 2 : 1;
        index += g_utf8_next_char(at) - at;
    }
    return count;
}

std::optional<std::string> read(const HickEditorSnapshot *snapshot, size_t start, size_t end) {
    HickEditorRange range;
    if (hick_editor_utf8_range(snapshot, start, end, &range) != HICK_EDITOR_OK)
        return std::nullopt;
    std::string result(range.end - range.start, '\0');
    if (hick_editor_read_utf8(snapshot, range.start, range.end,
                              reinterpret_cast<uint8_t *>(result.data()), result.size()) != HICK_EDITOR_OK)
        return std::nullopt;
    return result;
}

struct Projection {
    std::string text;
    std::vector<size_t> boundaries;
    bool folded = false;

    explicit Projection(size_t start) : boundaries{start} {}

    void append(std::string_view source, std::span<const size_t> soft = {}) {
        for (size_t index = 0; index < source.size();) {
            const char *begin = source.data() + index;
            const auto scalar = g_utf8_get_char(begin);
            auto length = static_cast<size_t>(g_utf8_next_char(begin) - begin);
            size_t units = scalar > 0xffff ? 2 : 1;
            const bool join = (scalar == '\r' || scalar == '\n')
                && std::binary_search(soft.begin(), soft.end(), boundaries.back());
            if (join) {
                if (scalar == '\r' && index + 1 < source.size() && source[index + 1] == '\n') length = units = 2;
                text += ' ';
                folded = true;
            } else if (scalar == '\r' && index + 1 < source.size() && source[index + 1] == '\n') {
                length = units = 2;
                text += '\n';
            } else if (scalar == '\r') {
                text += "␍";
            } else if (scalar == 0) {
                text += "␀";
            } else {
                text.append(source.substr(index, length));
            }
            boundaries.push_back(boundaries.back() + units);
            index += length;
        }
    }
};

void patch_native_text(GtkTextBuffer *buffer, std::string_view prior, std::string_view next, int base) {
    if (prior == next) return;
    size_t prefix = 0;
    while (prefix < std::min(prior.size(), next.size()) && prior[prefix] == next[prefix]) ++prefix;
    const auto continuation = [](char byte) { return (static_cast<unsigned char>(byte) & 0xc0) == 0x80; };
    while (prefix && ((prefix < prior.size() && continuation(prior[prefix])) ||
                      (prefix < next.size() && continuation(next[prefix])))) --prefix;
    size_t suffix = 0;
    while (suffix < std::min(prior.size(), next.size()) - prefix &&
           prior[prior.size() - suffix - 1] == next[next.size() - suffix - 1]) ++suffix;
    while (suffix && continuation(prior[prior.size() - suffix])) --suffix;
    GtkTextIter first, last;
    gtk_text_buffer_get_iter_at_offset(buffer, &first, base + g_utf8_strlen(prior.data(), prefix));
    gtk_text_buffer_get_iter_at_offset(buffer, &last, base + g_utf8_strlen(prior.data(), prior.size() - suffix));
    if (!gtk_text_iter_equal(&first, &last)) gtk_text_buffer_delete(buffer, &first, &last);
    const auto inserted = next.substr(prefix, next.size() - prefix - suffix);
    if (!inserted.empty()) gtk_text_buffer_insert(buffer, &first, inserted.data(), static_cast<int>(inserted.size()));
}

void install_native_text(GtkTextBuffer *buffer, std::string_view next,
                         std::optional<std::pair<int, int>> preserved = std::nullopt) {
    GtkTextIter first, last;
    gtk_text_buffer_get_bounds(buffer, &first, &last);
    const std::unique_ptr<char, decltype(&g_free)> owned(
        gtk_text_buffer_get_text(buffer, &first, &last, TRUE), g_free);
    const std::string_view prior(owned.get());
    if (prior == next) return;
    if (preserved && gtk_text_buffer_get_selection_bounds(buffer, &first, &last)) {
        const auto old_first = gtk_text_iter_get_offset(&first), old_last = gtk_text_iter_get_offset(&last);
        const auto start = g_utf8_offset_to_pointer(prior.data(), old_first) - prior.data();
        const auto end = g_utf8_offset_to_pointer(prior.data(), old_last) - prior.data();
        const auto next_start = g_utf8_offset_to_pointer(next.data(), preserved->first) - next.data();
        const auto next_end = g_utf8_offset_to_pointer(next.data(), preserved->second) - next.data();
        if (end > start && prior.substr(start, end - start) == next.substr(next_start, next_end - next_start)) {
            // Patch right first so the old left offsets still refer to the same
            // selected island. Never delete it merely because both ends changed.
            patch_native_text(buffer, prior.substr(end), next.substr(next_end), old_last);
            patch_native_text(buffer, prior.substr(0, start), next.substr(0, next_start), 0);
            return;
        }
        // Transfer the native selection before removing a disjoint old window.
        // Keeping it non-empty retains GTK's PRIMARY provider through this rebase.
        gtk_text_buffer_get_start_iter(buffer, &first);
        gtk_text_buffer_insert(buffer, &first, next.data(), static_cast<int>(next.size()));
        gtk_text_buffer_get_iter_at_offset(buffer, &first, preserved->first);
        gtk_text_buffer_get_iter_at_offset(buffer, &last, preserved->second);
        gtk_text_buffer_select_range(buffer, &last, &first);
        gtk_text_buffer_get_iter_at_offset(buffer, &first, g_utf8_strlen(next.data(), next.size()));
        gtk_text_buffer_get_end_iter(buffer, &last);
        gtk_text_buffer_delete(buffer, &first, &last);
        return;
    }
    patch_native_text(buffer, prior, next, 0);
}

using Selection = SourceSelection;

using Snapshot = std::unique_ptr<HickEditorSnapshot, decltype(&hick_editor_release)>;
using CodeIndex = std::unique_ptr<HickEditorCodeWrapIndex, decltype(&hick_editor_code_wrap_index_close)>;

struct CodeWrapRequest {
    Snapshot source;
    GWeakRef view;
    CodeWrapRequest(GtkTextView *widget, Snapshot revision) : source(std::move(revision)) {
        g_weak_ref_init(&view, G_OBJECT(widget));
    }
    ~CodeWrapRequest() { g_weak_ref_clear(&view); }
};

enum class FindMode { Next, Previous, ReplaceAll };

struct FindRequest {
    Snapshot source;
    GWeakRef view;
    size_t selection_version;
    Selection selection;
    std::string query, replacement;
    bool match_case;
    FindMode mode;

    FindRequest(GtkTextView *widget, Snapshot revision, size_t version, Selection selected,
                std::string query, std::string replacement, bool match_case, FindMode mode)
        : source(std::move(revision)), selection_version(version), selection(selected),
          query(std::move(query)), replacement(std::move(replacement)), match_case(match_case), mode(mode) {
        g_weak_ref_init(&view, G_OBJECT(widget));
    }
    ~FindRequest() { g_weak_ref_clear(&view); }
};

constexpr size_t find_limit = 10'000;

struct FindResult {
    std::vector<HickEditorRange> matches;
    bool excess = false;
};

struct Viewport {
    int inset;
    double horizontal;
    bool display_row = false;
    std::optional<size_t> source_column;
    bool reveal_caret = false;
    bool caret_geometry = false;
};

struct Checkpoint {
    Snapshot source;
    Selection selection;
    std::optional<size_t> whole_selection_row;
    std::optional<std::pair<size_t, Viewport>> reading;
};

struct Action {
    Checkpoint before;
    Checkpoint after;
};


template<class Map> auto canonical_native_boundary(Map &map, size_t prefix, size_t offset) {
    auto at = std::lower_bound(map.begin(), map.end(), offset);
    if (at == map.begin() && prefix < map.size()) at += prefix;
    return at;
}
bool native_base_tags(GtkTextView *view) {
    auto *table = gtk_text_buffer_get_tag_table(gtk_text_view_get_buffer(view));
    if (!gtk_text_tag_table_get_size(table)) return true;
    auto *owned = static_cast<GtkTextTag *>(g_object_get_data(G_OBJECT(view), "hickory-native-context-tag"));
    if (!owned || gtk_text_tag_table_get_size(table) != 1) return false;
    struct State { GtkTextTag *owned; bool same = true; } state{owned};
    gtk_text_tag_table_foreach(table, +[](GtkTextTag *tag, gpointer value) {
        auto &state = *static_cast<State *>(value); state.same &= tag == state.owned;
    }, &state);
    return state.same;
}
constexpr size_t native_paragraph_chunk_bytes = 32768;
constexpr size_t native_ascii_word_chunk_bytes = 4096;

bool ascii_native_ltr_paragraph(std::string_view text) {
    bool strong=false;
    for(size_t n=0;n<text.size();++n) {
        const auto c=static_cast<unsigned char>(text[n]);
        if(c=='\n' && n+1==text.size())continue;
        if(c<0x20 || c>0x7e)return false;
        strong|=(c>='a' && c<='z') || (c>='A' && c<='Z');
    }
    return strong;
}

bool simple_native_ltr_paragraph(std::string_view text) {
    if(ascii_native_ltr_paragraph(text))return true;
    bool strong = false;
    for (const char *at=text.data(); at<text.data()+text.size(); at=g_utf8_next_char(at)) {
        const auto c=g_utf8_get_char(at);
        if (c=='\n' && g_utf8_next_char(at)==text.data()+text.size()) continue;
        gunichar mirror;
        if (c<0x20 || c==0x85 || c==0x2028 || c==0x2029 || g_unichar_get_mirror_char(c,&mirror)) return false;
        const auto type=pango_bidi_type_for_unichar(c);
        strong |= type==PANGO_BIDI_TYPE_L;
        switch(type) {
        case PANGO_BIDI_TYPE_L: case PANGO_BIDI_TYPE_EN: case PANGO_BIDI_TYPE_ES: case PANGO_BIDI_TYPE_ET:
        case PANGO_BIDI_TYPE_CS: case PANGO_BIDI_TYPE_NSM: case PANGO_BIDI_TYPE_WS: case PANGO_BIDI_TYPE_ON:
        case PANGO_BIDI_TYPE_BN: break;
        default: return false;
        }
    }
    return strong;
}

size_t native_paragraph_chunk_end(std::string_view text, size_t first, size_t target, size_t minimum, bool ascii_cut=false) {
    if (target>=text.size()) return text.size();
    auto space=text.rfind(' ',target-1);
    while (space!=std::string_view::npos && space>=first) {
        const auto next=space+1;
        if (next<=minimum) break;
        if (g_unichar_isalnum(g_utf8_get_char(text.data()+next))) return next;
        if (!space) break;
        space=text.rfind(' ',space-1);
    }
    if(ascii_cut) {
        const auto bounded=first+std::min(native_ascii_word_chunk_bytes,text.size()-first);
        return bounded>minimum ? std::min(target,bounded) : target;
    }
    space=text.find(' ',target);
    while (space!=std::string_view::npos) {
        const auto next=space+1;
        if (next>=text.size() || g_unichar_isalnum(g_utf8_get_char(text.data()+next))) return next;
        space=text.find(' ',next);
    }
    return text.size();
}

using NativeItemAttributes=std::unique_ptr<PangoAttrList,decltype(&pango_attr_list_unref)>;
NativeItemAttributes native_item_attributes(std::string_view text,size_t characters,PangoLanguage *language,const std::function<bool()> &cancelled) {
    NativeItemAttributes attrs(pango_attr_list_new(),pango_attr_list_unref);
    if(text.size()<65536)return attrs;
    if(characters>=G_MAXINT)return NativeItemAttributes(nullptr,pango_attr_list_unref);
    std::vector<PangoLogAttr> positions(characters+1);
    pango_get_log_attrs(text.data(),int(text.size()),-1,language,positions.data(),int(positions.size()));
    const auto append=[&](size_t first,size_t last) {
        auto *attr=pango_attr_fallback_new(TRUE);attr->start_index=unsigned(first);attr->end_index=unsigned(last);pango_attr_list_insert(attrs.get(),attr);
    };
    size_t first=0,scalar=0;
    for(const char *at=text.data();at<text.data()+text.size();at=g_utf8_next_char(at),++scalar) {
        if(!(scalar%1024) && cancelled())return NativeItemAttributes(nullptr,pango_attr_list_unref);
        const auto byte=size_t(at-text.data());
        const auto c=g_utf8_get_char(at);
        const bool whitespace=g_unichar_isspace(c) && !g_unichar_iscntrl(c) && c!=0x2028 && c!=0x2029;
        if(byte-first>=8192 && (whitespace || positions[scalar].is_line_break) && positions[scalar].is_cursor_position
            && positions[scalar+1].is_cursor_position && positions[scalar+1].is_line_break) {
            append(first,byte);first=size_t(g_utf8_next_char(at)-text.data());
        }
    }
    if(first<text.size())append(first,text.size());
    return attrs;
}

using NativeParagraphRowSink = std::function<bool(size_t, const PangoLayoutLine *)>;

bool visit_native_paragraph_rows(std::string_view text, PangoContext *context, int width, int indent,
    GtkWrapMode wrap, PangoTabArray *tabs, const NativeParagraphRowSink &emit,
    const std::function<bool()> &cancelled=[] {return false;}) {
    if (!context || text.size()>G_MAXINT || width<=0 || width>G_MAXINT/PANGO_SCALE
        || indent>G_MAXINT/PANGO_SCALE || indent<G_MININT/PANGO_SCALE) return false;
    const auto layout_for = [&](std::string_view part, bool fixed_direction) {
        std::unique_ptr<PangoLayout,decltype(&g_object_unref)> layout(pango_layout_new(context),g_object_unref);
        pango_layout_set_text(layout.get(),part.empty() ? "" : part.data(),int(part.size()));
        pango_layout_set_width(layout.get(),wrap==GTK_WRAP_NONE ? -1 : width*PANGO_SCALE);
        pango_layout_set_indent(layout.get(),indent*PANGO_SCALE);
        pango_layout_set_tabs(layout.get(),tabs);
        pango_layout_set_wrap(layout.get(),wrap==GTK_WRAP_CHAR ? PANGO_WRAP_CHAR : wrap==GTK_WRAP_WORD ? PANGO_WRAP_WORD : PANGO_WRAP_WORD_CHAR);
        pango_layout_set_auto_dir(layout.get(),!fixed_direction);
        if(wrap!=GTK_WRAP_NONE && part.size()>=65536) {
            const auto attrs=native_item_attributes(part,size_t(g_utf8_strlen(part.data(),part.size())),pango_context_get_language(context),cancelled);
            if(!attrs)return decltype(layout)(nullptr,g_object_unref);
            pango_layout_set_attributes(layout.get(),attrs.get());
        }
        return layout;
    };
    const auto emit_line = [&](size_t first, size_t size, const PangoLayoutLine *line) {
        if (line->start_index<0 || line->length<0 || size_t(line->start_index)>size
            || size_t(line->length)>size-size_t(line->start_index)) return false;
        return emit(first,line);
    };
    const bool chunked = text.size()>native_paragraph_chunk_bytes && !indent && wrap!=GTK_WRAP_NONE
        && simple_native_ltr_paragraph(text);
    if (!chunked) {
        const auto layout=layout_for(text,false);
        if(!layout)return false;
        for (auto *node=pango_layout_get_lines_readonly(layout.get()); node; node=node->next)
            if (!emit_line(0,text.size(),static_cast<const PangoLayoutLine *>(node->data))) return false;
        return true;
    }
    const bool ascii_cut=(wrap==GTK_WRAP_CHAR || wrap==GTK_WRAP_WORD_CHAR) && ascii_native_ltr_paragraph(text);
    struct RestoreDirection {
        PangoContext *context; PangoDirection direction;
        ~RestoreDirection() { pango_context_set_base_dir(context,direction); }
    } restore{context,pango_context_get_base_dir(context)};
    pango_context_set_base_dir(context,PANGO_DIRECTION_LTR);
    size_t first=0;
    while (first<text.size()) {
        auto end=native_paragraph_chunk_end(text,first,first+std::min(native_paragraph_chunk_bytes,text.size()-first),first,ascii_cut);
        size_t next=first;
        for (;;) {
            const auto layout=layout_for(text.substr(first,end-first),true);
            if(!layout)return false;
            auto *lines=pango_layout_get_lines_readonly(layout.get());
            const bool final=end==text.size();
            if (!final && pango_layout_get_line_count(layout.get())<=(ascii_cut ? 2 : 1)) {
                const auto target=end+std::min(std::max(native_paragraph_chunk_bytes,end-first),text.size()-end);
                end=native_paragraph_chunk_end(text,first,target,end,ascii_cut);
                continue;
            }
            for (auto *node=lines; node; node=node->next) {
                const auto *line=static_cast<const PangoLayoutLine *>(node->data);
                if (!final && (!node->next || (ascii_cut && !node->next->next))) {
                    if (line->start_index<0 || size_t(line->start_index)>end-first) return false;
                    next=first+size_t(line->start_index);
                    break;
                }
                if (!emit_line(first,end-first,line)) return false;
            }
            if (final) next=text.size();
            break;
        }
        if (next<=first) return false;
        first=next;
    }
    return true;
}
struct NativeRowsStyle {
    int width, indent; GtkWrapMode wrap; guint serial, map_serial;
    PangoDirection direction; PangoGravity gravity; PangoGravityHint hint;
    bool round; double dpi; cairo_font_type_t type;
    std::string language, tab_key;
    std::optional<PangoMatrix> matrix;
    std::unique_ptr<PangoFontDescription, decltype(&pango_font_description_free)> font{nullptr, pango_font_description_free};
    std::unique_ptr<cairo_font_options_t, decltype(&cairo_font_options_destroy)> options{nullptr, cairo_font_options_destroy};
    std::unique_ptr<PangoTabArray, decltype(&pango_tab_array_free)> tabs{nullptr, pango_tab_array_free};
    static std::shared_ptr<NativeRowsStyle> capture(GtkTextView *view) {
        if (!gtk_widget_get_mapped(GTK_WIDGET(view)) || !native_base_tags(view)) return {};
        auto *context = gtk_text_view_get_ltr_context(view);
        auto *map = pango_context_get_font_map(context);
        auto *description = pango_context_get_font_description(context);
        if (!PANGO_IS_CAIRO_FONT_MAP(map) || !description) return {};
        GdkRectangle visible; gtk_text_view_get_visible_rect(view, &visible);
        const auto width = gint64(visible.width) - 1 - gtk_text_view_get_left_margin(view) - gtk_text_view_get_right_margin(view);
        if (width <= 0 || width > G_MAXINT / PANGO_SCALE
            || gtk_text_view_get_indent(view) > G_MAXINT / PANGO_SCALE || gtk_text_view_get_indent(view) < G_MININT / PANGO_SCALE) return {};
        auto style = std::make_shared<NativeRowsStyle>();
        style->width = width; style->indent = gtk_text_view_get_indent(view); style->wrap = gtk_text_view_get_wrap_mode(view);
        style->serial = pango_context_get_serial(context); style->map_serial = pango_font_map_get_serial(map);
        style->direction = pango_context_get_base_dir(context); style->gravity = pango_context_get_base_gravity(context);
        style->hint = pango_context_get_gravity_hint(context); style->round = pango_context_get_round_glyph_positions(context);
        style->dpi = pango_cairo_font_map_get_resolution(PANGO_CAIRO_FONT_MAP(map));
        style->type = pango_cairo_font_map_get_font_type(PANGO_CAIRO_FONT_MAP(map));
        style->language = pango_language_to_string(pango_context_get_language(context));
        if (const auto *matrix = pango_context_get_matrix(context)) style->matrix = *matrix;
        style->font.reset(pango_font_description_copy(description));
        const auto *options = pango_cairo_context_get_font_options(context);
        style->options.reset(options ? cairo_font_options_copy(options) : cairo_font_options_create());
        style->tabs.reset(gtk_text_view_get_tabs(view));
        if (style->tabs) { char *text = pango_tab_array_to_string(style->tabs.get()); style->tab_key = text; g_free(text); }
        return style;
    }
    bool same(const NativeRowsStyle &other) const {
        const auto equal_matrix = [&] {
            if (bool(matrix) != bool(other.matrix)) return false;
            if (!matrix) return true;
            const auto &a = *matrix, &b = *other.matrix;
            return a.xx == b.xx && a.xy == b.xy && a.yx == b.yx && a.yy == b.yy && a.x0 == b.x0 && a.y0 == b.y0;
        };
        return width == other.width && indent == other.indent && wrap == other.wrap && serial == other.serial && map_serial == other.map_serial
            && direction == other.direction && gravity == other.gravity && hint == other.hint && round == other.round
            && dpi == other.dpi && type == other.type && language == other.language && tab_key == other.tab_key
            && equal_matrix() && pango_font_description_equal(font.get(), other.font.get()) && cairo_font_options_equal(options.get(), other.options.get());
    }
};
struct NativeRowsRequest {
    Snapshot source; GWeakRef view; HickEditorRange line; std::shared_ptr<NativeRowsStyle> style;
    std::shared_ptr<std::atomic_bool> cancel;
    std::string barrier;
    NativeRowsRequest(Snapshot source, GtkTextView *view, HickEditorRange line, std::shared_ptr<NativeRowsStyle> style,
        std::shared_ptr<std::atomic_bool> cancel)
        : source(std::move(source)), line(line), style(std::move(style)), cancel(std::move(cancel)) {
        g_weak_ref_init(&this->view, G_OBJECT(view));
        if (const auto *path=g_getenv("HICKORY_NATIVE_ROWS_CANCEL_BARRIER")) barrier=path;
        if (g_getenv("HICKORY_EDITOR_TRACE_LAYOUT")) g_printerr("NATIVE_ROWS request-queued token=%p\n",static_cast<const void *>(this->cancel.get()));
    }
    ~NativeRowsRequest() {
        g_weak_ref_clear(&view);
        if (g_getenv("HICKORY_EDITOR_TRACE_LAYOUT")) g_printerr("NATIVE_ROWS request-released token=%p\n",static_cast<const void *>(cancel.get()));
    }
};
struct NativeContextState {
    size_t source;
    std::string controls;
    bool supported;
};
struct NativeRowsResult {
    std::vector<size_t> starts;
    std::vector<int64_t> origins;
    std::vector<int> ascents;
    std::vector<std::pair<unsigned,unsigned>> scalar_rows;
    unsigned scalar_length=0;
    bool scalar_rows_complete=false;
    std::string audit_hash;
    PangoDirection direction = PANGO_DIRECTION_LTR;
    std::vector<NativeContextState> contexts;
    bool context_complete = true;
    std::vector<std::pair<size_t, gunichar>> weak_marks;
    std::vector<std::string> bracket_prefixes;
};

#if GTK_CHECK_VERSION(4, 22, 0)
struct AccessibleSemanticIndex;
struct AccessibleRowIndex;
#endif
class Editor {
public:
    explicit Editor(std::string_view text)
        : source(hick_editor_open(bytes(text), text.size()), hick_editor_close),
          snapshot(source ? hick_editor_snapshot(source.get()) : nullptr, hick_editor_release) {}

    ~Editor() {
        cancel_native_rows("owner-closed");
#if GTK_CHECK_VERSION(4, 22, 0)
        cancel_accessible_logical("owner-closed");
        cancel_accessible_rows("owner-closed");
#endif
        if (primary_clipboard && view && gtk_widget_get_realized(GTK_WIDGET(view)))
            gtk_text_buffer_add_selection_clipboard(buffer, primary_clipboard);
        release_primary();
        release_ime();
        if (find_job)
            g_cancellable_cancel(find_job.get());
        release_presence();
        release_updates();
        release_rich();
        if (scroll_idle)
            g_source_remove(scroll_idle);
        if (vertical) {
            g_signal_handlers_disconnect_by_data(vertical, this);
            g_object_unref(vertical);
        }
        if (buffer) {
            g_signal_handlers_disconnect_by_data(buffer, this);
            g_object_unref(buffer);
        }
        if (rows) {
            g_signal_handlers_disconnect_by_data(rows, this);
            g_object_unref(rows);
        }
        if (native_horizontal) {
            g_signal_handlers_disconnect_by_data(native_horizontal, this);
            g_object_unref(native_horizontal);
        }
        if (columns) {
            g_signal_handlers_disconnect_by_data(columns, this);
            g_object_unref(columns);
        }
        if (view) {
            g_signal_handlers_disconnect_by_data(view, this);
            g_object_set_data(G_OBJECT(view), owner_key, nullptr);
            g_object_unref(view);
        }
    }

    bool show(size_t target_row, std::optional<size_t> caret = std::nullopt,
              std::optional<size_t> anchor = std::nullopt, bool select_document = false,
              std::optional<Viewport> viewport = std::nullopt,
              std::optional<Selection> retained = std::nullopt,
              std::optional<size_t> slice_start = std::nullopt) {
        cancel_prose_scroll();
        cancel_obsolete_native_rows();
        const auto count = hick_editor_line_count(snapshot.get());
        if (target_row >= count)
            return false;
        auto first = target_row > overscan_rows ? target_row - overscan_rows : 0;
        auto last = first + std::min(window_rows, count - first) - 1;
        HickEditorRange requested{};
        if (hick_editor_line_utf16(snapshot.get(), target_row, &requested) != HICK_EDITOR_OK) return false;
        const bool wide = gtk_text_view_get_wrap_mode(view) == GTK_WRAP_NONE && requested.end - requested.start > initial_units;
        if (wide) { first = target_row; last = first + std::min(window_rows, count - first) - 1; }
        auto budget = wide ? horizontal_budget() : initial_units;
        if (prose_wrap && prose_current()) {
            if (const auto *paragraph = prose_endings->at(requested.start);
                paragraph && paragraph->end - paragraph->start <= initial_units) {
                first = std::min(first, paragraph->first_line);
                last = std::max(last, paragraph->last_line);
            }
        }
        HickEditorRange low, high;
        if (hick_editor_line_utf16(snapshot.get(), first, &low) != HICK_EDITOR_OK ||
            hick_editor_line_utf16(snapshot.get(), last, &high) != HICK_EDITOR_OK)
            return false;
        size_t start = slice_start.value_or(low.start);
        if (!slice_start && caret && *caret - std::min(*caret, start) >= budget)
            start = *caret - budget / 2;
        if (start < low.start || start > high.end)
            return false;
        if (start != low.start) {
            HickEditorRange scalar;
            if (hick_editor_utf8_range(snapshot.get(), start, start, &scalar) != HICK_EDITOR_OK ||
                (read(snapshot.get(), start, start + 1) == "\n" &&
                 read(snapshot.get(), start - 1, start) == "\r"))
                ++start;
        }
        if (!wide && start == 0 && requested.start == 0 && requested.end > initial_units && !code_wrap && !prose_wrap
            && gtk_text_view_get_wrap_mode(view) == GTK_WRAP_WORD_CHAR && caret.value_or(0) < 4096) {
            const auto style = NativeRowsStyle::capture(view);
            auto head = read(snapshot.get(),0,8192);if(!head)head=read(snapshot.get(),0,8191);
            const int height = gtk_widget_get_height(GTK_WIDGET(view));
            if (style && !style->indent && height > 0 && head) {
                Projection probe(0);probe.append(*head);
                if (simple_native_ltr_paragraph(probe.text)) {
                    const std::unique_ptr<PangoLayout,decltype(&g_object_unref)> layout(pango_layout_new(gtk_text_view_get_ltr_context(view)),g_object_unref);
                    pango_layout_set_text(layout.get(),probe.text.data(),int(probe.text.size()));
                    pango_layout_set_width(layout.get(),style->width*PANGO_SCALE);pango_layout_set_wrap(layout.get(),PANGO_WRAP_WORD_CHAR);pango_layout_set_tabs(layout.get(),style->tabs.get());
                    int width=0,total=0;pango_layout_get_pixel_size(layout.get(),&width,&total);
                    const auto at=std::lower_bound(probe.boundaries.begin(),probe.boundaries.end(),caret.value_or(0));
                    if (at!=probe.boundaries.end() && *at==caret.value_or(0)) {
                        const auto byte=g_utf8_offset_to_pointer(probe.text.data(),at-probe.boundaries.begin())-probe.text.data();
                        PangoRectangle cursor;pango_layout_index_to_pos(layout.get(),int(byte),&cursor);
                        if (int64_t(total)*PANGO_SCALE-int64_t(cursor.y) >= int64_t(height)*PANGO_SCALE*4) budget=8192;
                    }
                }
            }
        }
        if (!wide && !primary_selecting && budget == initial_units && !code_wrap && !prose_wrap && gtk_text_view_get_wrap_mode(view) == GTK_WRAP_WORD_CHAR) {
            constexpr size_t smaller = 8192;
            const auto required = caret.value_or(start);
            const auto candidate = !slice_start && caret ? required - std::min(required - std::min(required,requested.start), smaller/2) : start;
            const auto aligned = native_row_start(candidate);
            const int height = gtk_widget_get_height(GTK_WIDGET(view));
            if (aligned && *aligned >= low.start && *aligned <= high.end && native_rows && native_rows_style && !native_rows_style->indent && required >= native_rows_line.start && required <= native_rows_line.end && height > 0 && required >= *aligned && required - *aligned < smaller
                && native_rows->starts.size() == native_rows->origins.size() && !native_rows->starts.empty()) {
                const auto end = *aligned + std::min(smaller, native_rows_line.end - *aligned);
                const auto &starts = native_rows->starts;const auto &origins = native_rows->origins;
                const auto row = [&](size_t source) { return size_t(std::upper_bound(starts.begin(),starts.end(),source)-starts.begin()-1); };
                const auto first = row(*aligned), at = row(required), last = row(end);
                const auto margin = int64_t(height)*PANGO_SCALE*2;
                if ((*aligned == low.start || origins[at]-origins[first] >= margin)
                    && (end == high.end || origins[last]-origins[at] >= margin)
                    && (!retained || (retained->caret >= *aligned && retained->caret <= end))) {
                    start = *aligned;budget = smaller;
                }
            }
        }
        bool row_aligned = false;
        const auto required = caret.value_or(start);
        if (const auto aligned = native_row_start(start); aligned && *aligned >= low.start
            && required >= *aligned && required - *aligned < budget) {
            start = *aligned; row_aligned = true;
        }
        auto end = start + std::min(budget, high.end - start);
        auto slice = read(snapshot.get(), start, end);
        if (!slice && end > start)
            slice = read(snapshot.get(), start, --end);
        if (!slice)
            return false;
        if (!slice->empty() && slice->back() == '\r' &&
            read(snapshot.get(), end, end + 1) == "\n")
            slice->pop_back();

        Projection next(start);
        next.append(*slice, prose_wrap && prose_current() ? std::span<const size_t>(prose_endings->starts) : std::span<const size_t>{});
        size_t context_prefix = 0;
        if (row_aligned && native_rows && native_rows_source && native_rows->context_complete && !code_wrap && !prose_wrap && gtk_text_view_get_wrap_mode(view) != GTK_WRAP_NONE
            && hick_editor_snapshot_matches(native_rows_source.get(), snapshot.get()) && start > native_rows_line.start && start < native_rows_line.end) {
            const auto state = std::upper_bound(native_rows->contexts.begin(), native_rows->contexts.end(), start,
                [](size_t offset, const NativeContextState &entry) { return offset < entry.source; });
            const auto *at = state == native_rows->contexts.begin() ? nullptr : &*std::prev(state);
            const auto weak = std::lower_bound(native_rows->weak_marks.begin(), native_rows->weak_marks.end(), start,
                [](const auto &entry, size_t offset) { return entry.first < offset; });
            if ((!at || at->supported) && weak != native_rows->weak_marks.end() && weak->first == start) {
                auto controls = std::string(native_rows->direction == PANGO_DIRECTION_RTL ? "\xE2\x80\x8F" : "\xE2\x80\x8E");
                if (at) controls += at->controls;
                const auto row = size_t(weak - native_rows->weak_marks.begin());
                if (row < native_rows->bracket_prefixes.size()) controls += native_rows->bracket_prefixes[row];
                char mark[7] = {}; const auto mark_bytes = g_unichar_to_utf8(weak->second, mark); controls.append(mark, mark_bytes);
                context_prefix = size_t(g_utf8_strlen(controls.c_str(), controls.size()));
                next.text.insert(0, controls); next.boundaries.insert(next.boundaries.begin(), context_prefix, start);
            }
        }
        HickEditorRange target;
        if (hick_editor_line_utf16(snapshot.get(), target_row, &target) != HICK_EDITOR_OK)
            return false;
        if (!caret && target.start > next.boundaries.back())
            return show(target_row, target.start, std::nullopt, select_document, viewport, retained);
        const auto position = caret.value_or(target.start);
        auto point = std::lower_bound(next.boundaries.begin(), next.boundaries.end(), position);
        if (context_prefix && point == next.boundaries.begin()) point += context_prefix;
        if (caret && (point == next.boundaries.end() || *point != position))
            return false;
        const auto display = point == next.boundaries.end() ? next.boundaries.size() - 1
                                                           : point - next.boundaries.begin();
        const auto keep = viewport && !select_document ? std::optional{retained.value_or(selection())}
                                                       : std::nullopt;
        native_window_reduced = !wide && budget < initial_units;native_window_recheck = false;
        close_rich_preview();
        installing = true;
        positioning = true;
        queued_viewport = viewport;
        ++selection_version;
        const bool changed_paragraphs = projected_soft != next.folded;
        boundaries = std::move(next.boundaries);
        native_context_prefix = context_prefix;
        projected_soft = next.folded;
        projection_dirty = false;
        std::optional<std::pair<int, int>> preserved;
        const auto selected = keep.value_or(Selection{anchor.value_or(position), position});
        if (select_document && boundaries.size() > 1) {
            preserved = std::pair{0, static_cast<int>(boundaries.size() - 1)};
        } else if (selected.anchor != selected.caret) {
            const auto a = canonical_native_boundary(boundaries, native_context_prefix, selected.anchor);
            const auto c = canonical_native_boundary(boundaries, native_context_prefix, selected.caret);
            const auto clipped_a = std::min(a, boundaries.end() - 1) - boundaries.begin();
            const auto clipped_c = std::min(c, boundaries.end() - 1) - boundaries.begin();
            if (clipped_a != clipped_c)
                preserved = std::minmax(static_cast<int>(clipped_a), static_cast<int>(clipped_c));
        }
        install_native_text(buffer, next.text, preserved);
        apply_native_row_direction();
        wrap_dirty = code_wrap || prose_wrap;
        GtkTextIter iter;
        gtk_text_buffer_get_iter_at_offset(buffer, &iter, static_cast<int>(display));
        gtk_text_buffer_move_mark(buffer, reveal_mark, &iter);
        auto bound = iter;
        auto insert = iter;
        parked.reset();
        const auto project = [&](size_t offset, GtkTextIter &mark) {
            auto found = canonical_native_boundary(boundaries, native_context_prefix, offset);
            gtk_text_buffer_get_iter_at_offset(buffer, &mark,
                static_cast<int>(std::min(found, boundaries.end() - 1) - boundaries.begin()));
            return found != boundaries.end() && *found == offset;
        };
        if (select_document) {
            // Keep the final clipped selection nonempty throughout reinstallation.
            // Collapsing it before select_all releases PRIMARY asynchronously;
            // that old release can later clear the newly restored selection.
            gtk_text_buffer_get_bounds(buffer, &insert, &bound);
            if (native_context_prefix) gtk_text_buffer_get_iter_at_offset(buffer, &insert, int(native_context_prefix));
        } else if (keep) {
            const bool anchor_mounted = project(keep->anchor, bound);
            const bool caret_mounted = project(keep->caret, insert);
            if (!anchor_mounted || !caret_mounted)
                parked = keep;
        } else if (anchor) {
            if (!project(*anchor, bound))
                parked = Selection{*anchor, position};
        }
        GtkTextIter current_insert, current_bound;
        gtk_text_buffer_get_iter_at_mark(buffer, &current_insert, gtk_text_buffer_get_insert(buffer));
        gtk_text_buffer_get_iter_at_mark(buffer, &current_bound, gtk_text_buffer_get_selection_bound(buffer));
        if (!gtk_text_iter_equal(&insert, &current_insert) || !gtk_text_iter_equal(&bound, &current_bound))
            gtk_text_buffer_select_range(buffer, &insert, &bound);
        whole_selection = false;
        if (select_document)
            select_all();
        if (viewport && changed_paragraphs) {
            prose_scroll_source = retain_source();
            prose_scroll_pending = true;
        }
        gtk_text_view_scroll_to_mark(view, reveal_mark, 0, TRUE, 0, position == hick_editor_utf16_length(snapshot.get()) ? 1 : 0);
        gtk_adjustment_configure(rows, target_row, 0, count, 1, 24, 1);
        const auto column = configure_horizontal(target_row, viewport ? std::nullopt : std::optional(position));
        if (column && !viewport) queued_viewport = Viewport{0, 0, false, *column};
        if (!viewport) {
            horizontal_reference.reset();
            if (column && *column == requested.start) {
                remember_horizontal_head();
            }
        }
        // Complete and retire this pointer viewport before later native motion.
        finish_pointer_viewport();
        installing = false;
        schedule_scroll();
        refresh_peer_highlights();
        schedule_primary();
        schedule_presence();
        update_find_actions();
        accessibility_changed();
        return true;
    }

    std::unique_ptr<HickEditorBuffer, decltype(&hick_editor_close)> source;
    Snapshot snapshot;
    GtkWidget *root = nullptr;
    GtkTextView *view = nullptr;
    GtkTextBuffer *buffer = nullptr;
    GtkTextMark *reveal_mark = nullptr;
    GtkAdjustment *rows = nullptr;
    GtkAdjustment *vertical = nullptr;
    GtkAdjustment *columns = nullptr, *native_horizontal = nullptr;
    GtkWidget *horizontal_bar = nullptr, *scroller = nullptr;
    std::optional<size_t> horizontal_row, deferred_column;
    Snapshot horizontal_reference{nullptr, hick_editor_release};
    double horizontal_travel = 0, previous_horizontal = 0;
    size_t horizontal_page() const;
    size_t horizontal_budget() const { return std::min(initial_units, std::max(size_t(512), horizontal_page() * 4)); }
    std::optional<size_t> configure_horizontal(size_t row, std::optional<size_t> caret = std::nullopt);
    void pan_horizontal(size_t column, double inset = 0);
    void mirror_horizontal();
    void remember_horizontal_head();
    std::vector<size_t> boundaries;
    bool installing = false;
    bool whole_selection = false, primary_selecting = false;
    GdkClipboard *primary_clipboard = nullptr;
    GdkContentProvider *primary_content = nullptr;
    guint primary_idle = 0;
    bool primary_changing = false;
    void schedule_primary();
    void publish_primary();
    void release_primary();
    std::optional<Selection> parked;
    size_t selection_version = 0;
    guint scroll_idle = 0;
    bool positioning = false;
    int allocated_width = 0, allocated_height = 0;
    bool native_window_reduced = false, native_window_recheck = false;
    double previous_scroll = 0;
    std::optional<Viewport> queued_viewport;
    std::optional<std::pair<size_t, Viewport>> pointer_reading;
    Snapshot pointer_reading_source{nullptr, hick_editor_release};
    bool pointer_extent_pending = false;
    std::optional<size_t> deferred_source_row;
    struct WrapMode { GtkWrapMode native; bool code, prose; };
    std::optional<WrapMode> deferred_wrap;
    bool code_wrap = false, prose_wrap = false, wrap_dirty = false, code_wrap_pending = false;
    Snapshot code_source{nullptr, hick_editor_release};
    CodeIndex code_index{nullptr, hick_editor_code_wrap_index_close};
    GtkTextTag *code_tags[2]{nullptr, nullptr};
    GtkTextTag *prose_tag = nullptr;
    std::shared_ptr<const ProseEndings> prose_endings;
    bool projected_soft = false, projection_dirty = false;
    Snapshot prose_scroll_source{nullptr, hick_editor_release};
    bool prose_scroll_pending = false;
    std::pair<size_t, Viewport> reading_position() const;
    void cancel_prose_scroll();
    bool prose_current() const;
    bool set_prose_endings(std::shared_ptr<const ProseEndings> endings);
    bool reproject_prose();
    void retire_prose();

    void mount(GtkWidget *root);
    void open_find();
    void close_find();
    void stop_find();
    void run_find(FindMode mode);
    void finish_find(FindRequest &request, FindResult result);
    void replace_current_match();
    bool replace_matches(const HickEditorSnapshot *base, std::span<const HickEditorRange> matches, std::string_view text);
    bool search_ready() const;
    bool can_replace_match() const;
    void update_find_actions();
    void mount_find(GtkOverlay *overlay);
    GtkWidget *find_panel = nullptr;
    GtkEntry *find_query = nullptr, *find_replacement = nullptr;
    GtkCheckButton *find_case = nullptr;
    GtkLabel *find_status = nullptr;
    GtkWidget *find_replace = nullptr, *find_replace_all = nullptr;
    std::unique_ptr<GCancellable, decltype(&g_object_unref)> find_job{nullptr, g_object_unref};
    Snapshot find_source{nullptr, hick_editor_release};
    std::optional<HickEditorRange> find_match;
    void set_native_wrap(GtkWrapMode mode, bool code = false, bool prose = false);
    void prepare_code_wrap();
    void refresh_wrap();
    void refresh_prose_wrap();
    bool remember_reading_position();
    bool enable_tables(bool enabled);
    bool show_table_preview(std::optional<HickEditorRange> upgrade = std::nullopt);
    bool set_equation_renderer(EquationRenderer renderer);
    bool show_equation_preview();
    void close_rich_preview();
    void release_rich();
    void rich_changed();
#ifdef HICK_EDITOR_GTK_MARKDOWN
    void schedule_rich(guint delay = 90);
    void index_rich(bool opening);
    std::optional<GdkRectangle> preview_anchor() const;
    void open_preview(GtkWidget *content, const GdkRectangle &anchor, bool equation);
    bool tables_enabled = false;
    EquationRenderer equation_renderer;
    size_t equation_renderer_version = 0;
    bool rich_opening_worker = false;
    bool rich_exact_worker = false;
    bool rich_needs_opening = true;
    guint rich_timer = 0;
    GtkWidget *rich_popover = nullptr;
    bool preview_is_equation = false;
    bool rich_index_includes_math = false;
    bool rich_index_opening = false;
    std::optional<HickEditorRange> opening_table_rows;
    std::unique_ptr<HickEditorTableIndex, decltype(&hick_editor_table_index_close)>
        rich_index{nullptr, hick_editor_table_index_close};
#endif
    Viewport viewport(int inset = 0) const;
    void clear_pointer_reading();
    void remember_pointer_reading();
    void restore_pointer_extent();
    void before_pointer_input();
    void validate_pointer_layout();
    bool finish_pointer_viewport();
    void apply_viewport(const Viewport &position);
    void schedule_scroll();
    void synchronize_scroll();
    bool scroll_wrapped_slice(bool down, const GdkRectangle &visible);
    void scroll_to_source_row(size_t row);
    Selection selection() const;
    void select_all();
    void clipboard(bool cut);
    void paste();
    bool insert_oversized(std::string_view text);
    std::optional<std::string> native_input(size_t start, std::string_view text) const;
    void replace_selection(std::string_view text);
    bool replace_range(const HickEditorSnapshot *base, size_t first, size_t last, std::string_view text,
                       std::optional<size_t> anchor_after = std::nullopt);
    bool replace_source(const HickEditorSnapshot *base, size_t first, size_t last, std::string_view text);
    bool stage_native_edit(size_t first, size_t last, std::string_view text, size_t inserted_units);
    struct Draft { size_t first, old_end, new_end; };
    std::optional<Draft> plain_draft;
    bool finish_plain_action(const Checkpoint &before, bool failed);
    Snapshot retain_source() const;
    const HickEditorSnapshot *published_snapshot() const;
    void apply_native_row_direction();
    GtkTextTag *native_rows_direction = nullptr;
    size_t native_context_prefix = 0; bool clear_context_after_delete = false;
    std::optional<size_t> native_row_start(size_t start);
    bool reconcile_native_rows();
    Snapshot native_rows_source{nullptr, hick_editor_release};
    struct NativeCheckpointReading {
        Snapshot source;std::shared_ptr<NativeRowsStyle> style;size_t version;
        Selection selected;std::pair<size_t,Viewport> reading;
    };
    std::optional<NativeCheckpointReading> native_checkpoint_reading;
    std::unique_ptr<NativeRowsResult> native_rows;
    std::shared_ptr<NativeRowsStyle> native_rows_style;
    HickEditorRange native_rows_line{};
    bool native_rows_pending = false, native_rows_dirty = false, native_rows_used = false;
    Snapshot native_rows_requested_source{nullptr,hick_editor_release};
    std::shared_ptr<NativeRowsStyle> native_rows_requested_style;
    HickEditorRange native_rows_requested_line{};
    bool native_rows_requested_terminated=false;
    std::shared_ptr<std::atomic_bool> native_rows_cancel;
    void cancel_native_rows(const char *reason);
    void cancel_obsolete_native_rows();
    DocumentCoordinates document_coordinates{nullptr, hick_editor_projection_close};
    bool document_coordinates_pending = false;
    DocumentCoordinatesReady document_coordinates_ready;
    void prepare_document_coordinates();
    void accessibility_changed();
#if GTK_CHECK_VERSION(4, 22, 0)
    bool accessible_active = false, accessible_diff_pending = false;
    std::shared_ptr<const AccessibleSemanticIndex> accessible_semantics;
    std::shared_ptr<const AccessibleRowIndex> accessible_rows, accessible_rows_inflight;
    std::shared_ptr<std::atomic_bool> accessible_rows_cancel;
    void cancel_accessible_rows(const char *reason);
    void cancel_obsolete_accessible_rows();
    bool accessible_rows_pending = false, accessible_logical_pending = false;
    bool accessible_native_rows_waiting=false;
    std::shared_ptr<std::atomic_bool> accessible_logical_cancel;
    std::shared_ptr<const AccessibleSemanticIndex> accessible_logical_index;
    void cancel_accessible_logical(const char *reason);
    void prepare_accessible_logical();
    GBytes *accessible_semantic_contents(HickEditorRange line, size_t offset,
        GtkAccessibleTextGranularity granularity, unsigned *first, unsigned *last);
    Snapshot accessible_announced_source{nullptr, hick_editor_release};
    struct AccessiblePayload { unsigned first, last; std::string text; };
    std::optional<AccessiblePayload> accessible_payload;
    Selection accessible_last{};
    HickEditorProjection *accessible_projection() {
        if (!accessible_active) {
            accessible_active = true;
            gtk_accessible_update_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, TRUE, -1);
        }
        accessibility_changed();
        return !document_coordinates_pending && document_coordinates
            && hick_editor_projection_matches(document_coordinates.get(), published_snapshot()) ? document_coordinates.get() : nullptr;
    }
    std::optional<size_t> accessible_source(size_t offset) {
        auto *index = accessible_projection();
        if (!offset) return 0;
        size_t source;
        return hick_editor_projection_to_utf16(index, offset, &source) == HICK_EDITOR_OK
            ? std::optional<size_t>{source} : std::nullopt;
    }
    std::optional<size_t> accessible_position(size_t source) {
        auto *index = accessible_projection();
        if (!source) return 0;
        size_t offset;
        return hick_editor_projection_from_utf16(index, source, &offset) == HICK_EDITOR_OK
            ? std::optional<size_t>{offset} : std::nullopt;
    }
    Selection accessible_selection() {
        if (!installing && !pending && !grouping && !ime_checkpoint) accessible_last = selection();
        return ime_checkpoint ? ime_checkpoint->selection : accessible_last;
    }
#endif
    bool is_collaborative() const;
    bool open_replica(uint32_t actor);
    std::optional<uint32_t> actor_id() const;
    bool replica_idle() const;
    bool history_confirmed(std::span<const uint8_t> update) const;
    bool on_local_update(LocalReplicaUpdate callback);
    bool on_local_caret(LocalReplicaUpdate callback);
    bool on_local_selection(LocalSelectionUpdate callback);
    bool set_peer_selection(uint32_t actor, const RelativeSelection &selection, GdkRGBA color);
    std::optional<SourceSelection> peer_selection(uint32_t actor) const;
    bool set_peer_caret(uint32_t actor, std::span<const uint8_t> anchor, GdkRGBA color);
    std::optional<size_t> peer_caret(uint32_t actor) const;
    void schedule_presence();
    void release_presence();
    void refresh_peer_highlights();
    void release_updates();
    std::optional<std::vector<uint8_t>> state_vector() const;
    std::optional<std::vector<uint8_t>> update_since(std::span<const uint8_t> vector) const;
    ReplicaUpdate apply_update(std::span<const uint8_t> update);
    void finish_replica_action(const Checkpoint &before, bool failed);
    bool can_replay_replica(bool backward) const;
    void replay_replica(bool backward);
#ifdef HICK_EDITOR_GTK_COLLABORATION
    ReplicaUpdate update_replica(const std::function<ReplicaUpdate()> &change);
    void queue_local_update(const HickEditorBlob *blob);
    void refresh_peer_carets();
    void snapshot_peer_carets(GtkSnapshot *layer);
    struct PeerCaret {
        RelativeSelection position;
        GdkRGBA color;
        std::optional<size_t> caret, anchor;
        GtkTextTag *highlight = nullptr;
    };
    void resolve_peer_caret(PeerCaret &peer) const;
    void refresh_peer_highlight(PeerCaret &peer);
    std::unique_ptr<HickEditorReplica, decltype(&hick_editor_replica_close)>
        replica{nullptr, hick_editor_replica_close};
    std::optional<Draft> draft;
    LocalReplicaUpdate local_update;
    std::deque<std::vector<uint8_t>> pending_updates;
    guint update_idle = 0;
    uint32_t replica_actor = 0;
    struct CompositionSelection { RelativeSelection before, after; };
    std::map<uint64_t, CompositionSelection> composition_selections;
    std::optional<RelativeSelection> relative_selection(const HickEditorSnapshot* base, Selection selected) const;
    std::map<uint32_t, PeerCaret> peers;
    LocalReplicaUpdate local_caret;
    std::vector<uint8_t> sent_caret;
    LocalSelectionUpdate local_selection;
    std::optional<RelativeSelection> sent_selection;
    guint presence_idle = 0;
#endif
    bool replace(int first, int end, std::string_view text);
    bool restore(const Checkpoint &checkpoint);
    bool show_checkpoint(const Checkpoint &checkpoint);
    void replay(bool backward);
    void update_history_actions();
    Checkpoint checkpoint() const;
    void finish_action();

    std::optional<Checkpoint> pending;
    std::deque<Action> history;
    size_t history_cursor = 0;
    bool grouping = false;
    bool refused = false;
    bool preediting = false;
    GtkIMContext* ime_context = nullptr; // Borrowed from GtkTextView's controller.
    std::vector<std::pair<guint, gulong>> ime_hooks;
    std::optional<Checkpoint> ime_checkpoint;
    guint ime_idle = 0;
    bool ime_committing = false;
    std::string ime_candidate;
    void attach_ime();
    void release_ime();
    void begin_ime();
    void finish_ime(const char* candidate);
};
struct DocumentCoordinateRequest {
    Snapshot source;
    GWeakRef view;
    DocumentCoordinateRequest(Snapshot captured, GtkTextView *widget) : source(std::move(captured)) {
        g_weak_ref_init(&view, G_OBJECT(widget));
    }
    ~DocumentCoordinateRequest() { g_weak_ref_clear(&view); }
};

void Editor::prepare_document_coordinates() {
    if (document_coordinates_pending || grouping || pending || installing || ime_checkpoint) return;
    if (document_coordinates && hick_editor_projection_matches(document_coordinates.get(), published_snapshot())) return;
    document_coordinates_pending = true;
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *result, gpointer) {
        auto *task = G_TASK(result);
        auto &request = *static_cast<DocumentCoordinateRequest *>(g_task_get_task_data(task));
        DocumentCoordinates index(static_cast<HickEditorProjection *>(g_task_propagate_pointer(task, nullptr)), hick_editor_projection_close);
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget) return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor) {
            editor->document_coordinates_pending = false;
            if (index && hick_editor_snapshot_matches(request.source.get(), editor->published_snapshot())) {
                editor->document_coordinates = std::move(index);
                editor->accessibility_changed();
                // The subscriber may destroy the owner. Retain the callable and
                // never access editor again after invoking it.
                auto ready = editor->document_coordinates_ready;
                if (ready) ready();
            } else if (index) editor->prepare_document_coordinates();
        }
        g_object_unref(widget);
    }, nullptr);
    Snapshot captured(hick_editor_preview_replace(published_snapshot(), 0, 0, nullptr, 0), hick_editor_release);
    g_task_set_task_data(task, new DocumentCoordinateRequest(std::move(captured), view),
        +[](gpointer data) { delete static_cast<DocumentCoordinateRequest *>(data); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *) {
        const auto &request = *static_cast<DocumentCoordinateRequest *>(data);
        g_task_return_pointer(task, hick_editor_projection_open(request.source.get()),
            +[](gpointer data) { hick_editor_projection_close(static_cast<HickEditorProjection *>(data)); });
    });
    g_object_unref(task);
}
bool Editor::replace(int first, int end, std::string_view text) {
    if (!gtk_text_view_get_editable(view) || parked || first < 0 || end < first ||
        static_cast<size_t>(end) >= boundaries.size() ||
        text.find('\r') != std::string_view::npos || text.find('\0') != std::string_view::npos ||
        (!text.empty() && !g_utf8_validate(text.data(), text.size(), nullptr)))
        return false;
    const size_t retain_context = first == int(native_context_prefix) ? native_context_prefix : 0;
    if (first < int(native_context_prefix) && !whole_selection) return false;
    const bool replaces_document = whole_selection && (first == 0 || retain_context) && end != 0 &&
                                   static_cast<size_t>(end) == boundaries.size() - 1 && text.empty();
    if (whole_selection && !replaces_document)
        return false;
    const auto start = replaces_document ? 0 : boundaries[first];
    const auto stop = replaces_document ? hick_editor_utf16_length(snapshot.get()) : boundaries[end];

    const bool left_cr = start > 0 && read(snapshot.get(), start - 1, start) == "\r";
    if (text.empty() && left_cr && read(snapshot.get(), stop, stop + 1) == "\n")
        return false;
    const auto inserted = native_input(start, text);
    if (!inserted)
        return false;
    Projection projected(start);
    projected.append(*inserted);
    const auto length = projected.boundaries.back() - start;
    if (!replaces_document && boundaries.back() - boundaries.front() - (stop - start) + length + native_context_prefix > window_units)
        return false;

    auto before = pending ? std::nullopt : std::optional{checkpoint()};
    if (!stage_native_edit(start, stop, *inserted, length))
        return false;
    if (before)
        pending = std::move(before);
    rich_changed();

    // Keep offsets after the edit relative to the new end of the insertion.
    if (replaces_document) {
        whole_selection = false;
        boundaries = std::move(projected.boundaries);
        native_context_prefix = retain_context;
        clear_context_after_delete = retain_context;
        if (retain_context) boundaries.insert(boundaries.begin(), retain_context, 0);
        installing = true;
        gtk_adjustment_set_value(rows, 0);
        installing = false;
    } else {
        for (auto following = boundaries.begin() + end + 1; following != boundaries.end(); ++following)
            *following = *following - stop + start + length;
        auto point = boundaries.erase(boundaries.begin() + first + 1, boundaries.begin() + end + 1);
        boundaries.insert(point, projected.boundaries.begin() + 1, projected.boundaries.end());
    }
    gtk_adjustment_set_upper(rows, std::max(gtk_adjustment_get_value(rows) + 1,
        static_cast<double>(hick_editor_line_count(snapshot.get()))));
    return true;
}

std::optional<std::string> Editor::native_input(size_t start, std::string_view text) const {
    size_t row;
    HickEditorRange line;
    if (hick_editor_line_at(snapshot.get(), start, &row) != HICK_EDITOR_OK ||
        hick_editor_line_utf16(snapshot.get(), row, &line) != HICK_EDITOR_OK)
        return std::nullopt;
    const bool crlf = (start > 0 && text.starts_with('\n') && read(snapshot.get(), start - 1, start) == "\r") ||
                      (line.end - line.start >= 2 && read(snapshot.get(), line.end - 2, line.end) == "\r\n");
    if (!crlf)
        return std::string(text);
    std::string inserted;
    inserted.reserve(text.size());
    for (const char value : text) {
        if (value == '\n')
            inserted += '\r';
        inserted += value;
    }
    return inserted;
}
void Editor::clear_pointer_reading() {
    pointer_reading.reset();
    pointer_reading_source.reset();
    pointer_extent_pending = false;
}

void Editor::remember_pointer_reading() {
    if (pointer_extent_pending || !primary_selecting || (!code_wrap && !prose_wrap) || installing || positioning
        || preediting || ime_checkpoint || grouping || pending || !gtk_widget_get_mapped(GTK_WIDGET(view))) return;
    pointer_reading = reading_position();
    pointer_reading_source = retain_source();
}

void Editor::restore_pointer_extent() {
    if (!primary_selecting || (!code_wrap && !prose_wrap) || installing || positioning || preediting || ime_checkpoint
        || grouping || pending || !pointer_reading || !gtk_widget_get_mapped(GTK_WIDGET(view))
        || !hick_editor_snapshot_matches(pointer_reading_source.get(), snapshot.get())) return;
    const auto [offset, position] = *pointer_reading;
    const auto at = canonical_native_boundary(boundaries, native_context_prefix, offset);
    if (at == boundaries.end() || *at != offset) return;
    pointer_extent_pending = true;
    const bool guarded = std::exchange(installing, true);
    GtkTextIter prior, target;
    gtk_text_buffer_get_iter_at_mark(buffer, &prior, reveal_mark);
    gtk_text_buffer_get_iter_at_offset(buffer, &target, int(at - boundaries.begin()));
    gtk_text_buffer_move_mark(buffer, reveal_mark, &target);
    apply_viewport(position);
    gtk_text_buffer_move_mark(buffer, reveal_mark, &prior);
    installing = guarded;
}

void Editor::before_pointer_input() {
    if (pointer_extent_pending) {
        restore_pointer_extent();
        pointer_extent_pending = false;
    }
    finish_pointer_viewport();
}

void Editor::validate_pointer_layout() {
    // GtkTextView's snapshot completes its pending native layout validation.
    // A coordinate query alone can still read estimated paragraph heights.
    auto *native_snapshot = gtk_snapshot_new();
    GTK_WIDGET_GET_CLASS(view)->snapshot(GTK_WIDGET(view), native_snapshot);
    auto *node = gtk_snapshot_free_to_node(native_snapshot);
    if (node) gsk_render_node_unref(node);
}

bool Editor::finish_pointer_viewport() {
    if (!primary_selecting || !positioning || !queued_viewport || preediting || ime_checkpoint || grouping || pending
        || !gtk_widget_get_mapped(GTK_WIDGET(view))) return false;
    if (prose_scroll_source && !hick_editor_snapshot_matches(prose_scroll_source.get(), snapshot.get())) {
        cancel_prose_scroll();
        return false;
    }
    const auto position = *std::exchange(queued_viewport, std::nullopt);
    const bool guarded = std::exchange(installing, true);
    if ((code_wrap || prose_wrap) && std::exchange(wrap_dirty, false)) refresh_wrap();
    validate_pointer_layout();
    apply_viewport(position);
    if (code_wrap || prose_wrap) {
        GtkTextIter point;
        gtk_text_buffer_get_iter_at_mark(buffer, &point, reveal_mark);
        pointer_reading = std::pair{boundaries.at(gtk_text_iter_get_offset(&point)), position};
        pointer_reading_source = retain_source();
    }
    previous_scroll = gtk_adjustment_get_value(vertical);
    positioning = false;
    prose_scroll_pending = false;
    prose_scroll_source.reset();
    installing = guarded;
    return true;
}

void Editor::apply_viewport(const Viewport &position) {
    GtkTextIter iter;
    gtk_text_buffer_get_iter_at_mark(buffer, &iter, reveal_mark);
    int top;
    int inset = position.inset;
    if (position.display_row) {
        GdkRectangle glyph;
        if (position.caret_geometry) gtk_text_view_get_cursor_locations(view,&iter,&glyph,nullptr);
        else gtk_text_view_get_iter_location(view, &iter, &glyph);
        top = glyph.y;
        inset = std::min(inset, std::max(0, glyph.height - 1));
    } else {
        gtk_text_view_get_line_yrange(view, &iter, &top, nullptr);
    }
    const bool guarded = std::exchange(installing, true);
    gtk_adjustment_set_value(vertical, top + inset);
    double horizontal = position.horizontal;
    if (position.source_column) {
        const auto at = canonical_native_boundary(boundaries, native_context_prefix, *position.source_column);
        if (at != boundaries.end() && *at == *position.source_column) {
            GtkTextIter origin;
            gtk_text_buffer_get_iter_at_offset(buffer, &origin, int(at - boundaries.begin()));
            GdkRectangle glyph; gtk_text_view_get_iter_location(view, &origin, &glyph);
            horizontal = glyph.x + position.horizontal;
        }
    }
    gtk_adjustment_set_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)), horizontal);
    if (position.source_column && horizontal_row) {
        HickEditorRange row{};
        if (hick_editor_line_utf16(snapshot.get(), *horizontal_row, &row) == HICK_EDITOR_OK && *position.source_column >= row.start)
            gtk_adjustment_set_value(columns, double(*position.source_column - row.start));

    }
    installing = guarded;
    if (position.reveal_caret && !parked)
        gtk_text_view_scroll_mark_onscreen(view, gtk_text_buffer_get_insert(buffer));
}

Viewport Editor::viewport(int inset) const {
    return {inset, gtk_adjustment_get_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)))};
}

size_t Editor::horizontal_page() const {
    auto *layout = gtk_widget_create_pango_layout(GTK_WIDGET(view), "0");
    int width = 1; pango_layout_get_pixel_size(layout, &width, nullptr); g_object_unref(layout);
    return size_t(std::max(1, std::max(1, gtk_widget_get_width(GTK_WIDGET(view))) / std::max(1, width)));
}

std::optional<size_t> Editor::configure_horizontal(size_t row, std::optional<size_t> caret) {
    HickEditorRange line{};
    const bool wide = gtk_text_view_get_wrap_mode(view) == GTK_WRAP_NONE &&
        hick_editor_line_utf16(snapshot.get(), row, &line) == HICK_EDITOR_OK && line.end - line.start > initial_units;
    const bool guarded = std::exchange(installing, true);
    if (!wide) {
        const bool leaving = horizontal_row.has_value();
        horizontal_row.reset();
        horizontal_reference.reset();
        if (leaving) gtk_adjustment_set_value(native_horizontal, 0);
        gtk_widget_set_visible(horizontal_bar, FALSE);
        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_AUTOMATIC, GTK_POLICY_EXTERNAL);
        gtk_adjustment_configure(columns, 0, 0, 0, 1, 1, 0);
        installing = guarded;
        return std::nullopt;
    }
    if (horizontal_row != row) horizontal_reference.reset();
    const auto page = horizontal_page();
    const auto length = line.end - line.start;
    const auto maximum = length - std::min(length, page);
    auto column = horizontal_row == row ? size_t(gtk_adjustment_get_value(columns))
        : boundaries.empty() ? size_t(0) : std::clamp(boundaries.front(), line.start, line.end) - line.start;
    horizontal_row = row;
    if (caret && *caret >= line.start && *caret <= line.end) {
        const auto at = *caret - line.start;
        if (at < column) column = at;
        else if (at >= column + page) column = at - page + 1;
    }
    column = std::min(column, maximum);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_EXTERNAL, GTK_POLICY_EXTERNAL);
    gtk_widget_set_visible(horizontal_bar, TRUE);
    gtk_adjustment_configure(columns, double(column), 0, double(length), 1, double(page), double(page));
    installing = guarded;
    return line.start + column;
}

void Editor::remember_horizontal_head() {
    horizontal_reference.reset();
    if (!horizontal_row) return;
    HickEditorRange row{};
    if (hick_editor_line_utf16(snapshot.get(), *horizontal_row, &row) != HICK_EDITOR_OK) return;
    auto end = row.start + std::min(size_t(64), row.end - row.start);
    auto prefix = read(snapshot.get(), row.start, end);
    if (!prefix && end > row.start) prefix = read(snapshot.get(), row.start, --end);
    if (prefix && pango_find_base_dir(prefix->data(), int(prefix->size())) == PANGO_DIRECTION_LTR) {
        horizontal_reference = retain_source();
        horizontal_travel = 0;
    }
}

void Editor::mirror_horizontal() {
    if (!horizontal_row || positioning || installing || preediting || grouping || pending) return;
    GdkRectangle visible;
    GtkTextIter first;
    gtk_text_view_get_visible_rect(view, &visible);
    gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
    const auto offset = size_t(gtk_text_iter_get_offset(&first));
    HickEditorRange row{};
    if (offset >= boundaries.size() || hick_editor_line_utf16(snapshot.get(), *horizontal_row, &row) != HICK_EDITOR_OK
        || boundaries[offset] < row.start || boundaries[offset] >= row.end) return;
    if (horizontal_reference && !hick_editor_snapshot_matches(horizontal_reference.get(), snapshot.get())) horizontal_reference.reset();
    if (horizontal_reference && horizontal_travel <= 0.000001 &&
        (boundaries[offset] != row.start || gtk_adjustment_get_value(native_horizontal) > 0.000001)) {
        horizontal_travel = 0;
        installing = true; gtk_adjustment_set_value(columns, 0); installing = false;
        pan_horizontal(0);
        return;
    }
    installing = true;
    gtk_adjustment_set_value(columns, double(boundaries[offset] - row.start));
    installing = false;
    const auto origin = boundaries[offset];
    const bool near_head = boundaries.front() > row.start && origin - boundaries.front() < horizontal_page();
    const bool near_tail = boundaries.back() < row.end && origin + horizontal_page() * 2 > boundaries.back();
    if (near_head || near_tail) {
        GdkRectangle glyph; gtk_text_view_get_iter_location(view, &first, &glyph);
        pan_horizontal(origin - row.start, gtk_adjustment_get_value(native_horizontal) - glyph.x);
    }
}

void Editor::pan_horizontal(size_t column, double inset) {
    if (!horizontal_row) return;
    close_rich_preview();
    if (preediting || grouping || pending) { deferred_column = column; return; }
    HickEditorRange line{};
    if (hick_editor_line_utf16(snapshot.get(), *horizontal_row, &line) != HICK_EDITOR_OK) return;
    auto origin = line.start + std::min(column, line.end - line.start);
    if (!read(snapshot.get(), origin, origin)) --origin;
    if (origin && read(snapshot.get(), origin - 1, origin + 1) == "\r\n") --origin;
    const auto needed = origin + std::min(line.end - origin, horizontal_page() * 2);
    if (origin < boundaries.front() || needed > boundaries.back()
        || (boundaries.front() > line.start && origin - boundaries.front() < horizontal_page())) {
        const auto start = origin - std::min(origin - line.start, horizontal_budget() / 4);
        show(*horizontal_row, origin, std::nullopt, whole_selection, Viewport{0, inset, false, origin}, selection(), start);
        return;
    }
    const auto point = canonical_native_boundary(boundaries, native_context_prefix, origin);
    if (point == boundaries.end() || *point != origin) return;
    GtkTextIter mark;
    gtk_text_buffer_get_iter_at_offset(buffer, &mark, int(point - boundaries.begin()));
    gtk_text_buffer_move_mark(buffer, reveal_mark, &mark);
    positioning = true;
    queued_viewport = Viewport{0, inset, false, origin};
    finish_pointer_viewport();
    schedule_scroll();
}

void Editor::cancel_native_rows(const char *reason) {
    if (native_rows_cancel && !native_rows_cancel->exchange(true,std::memory_order_relaxed)
        && g_getenv("HICKORY_EDITOR_TRACE_LAYOUT"))
        g_printerr("NATIVE_ROWS cancel_requested token=%p reason=%s\n",static_cast<const void *>(native_rows_cancel.get()),reason);
}
void Editor::cancel_obsolete_native_rows() {
    if (!native_rows_pending || !native_rows_requested_source) return;
    const auto current=NativeRowsStyle::capture(view);
    if (!current || !native_rows_requested_style->same(*current)
        || !hick_editor_snapshot_matches(native_rows_requested_source.get(),published_snapshot())
        || code_wrap || prose_wrap || installing || pending || grouping || preediting || ime_checkpoint)
        cancel_native_rows("source-style-mode-or-provisional");
}
std::optional<size_t> Editor::native_row_start(size_t start) {
    cancel_obsolete_native_rows();
    if (code_wrap || prose_wrap || gtk_text_view_get_wrap_mode(view) == GTK_WRAP_NONE || preediting || ime_checkpoint || pending || grouping) return {};
    if (native_rows_source && !hick_editor_snapshot_matches(native_rows_source.get(), snapshot.get())) {
        native_rows.reset(); native_rows_source.reset(); native_rows_used = false;
    }
    size_t row; HickEditorRange line;
    if (hick_editor_line_at(snapshot.get(), start, &row) != HICK_EDITOR_OK
        || hick_editor_line_utf16(snapshot.get(), row, &line) != HICK_EDITOR_OK || line.end - line.start <= initial_units) return {};
    auto style = NativeRowsStyle::capture(view);
    if (!style) return {};
    if (native_rows && native_rows_source && hick_editor_snapshot_matches(native_rows_source.get(), snapshot.get())
        && native_rows_line.start == line.start && native_rows_line.end == line.end && native_rows_style->same(*style)) {
        if (!native_rows->context_complete) return {};
        const auto context = std::upper_bound(native_rows->contexts.begin(), native_rows->contexts.end(), start,
            [](size_t offset, const NativeContextState &entry) { return offset < entry.source; });
        if (context != native_rows->contexts.begin() && !std::prev(context)->supported) return {};
        if (primary_selecting && !native_rows_used) return {};
        const auto after = std::upper_bound(native_rows->starts.begin(), native_rows->starts.end(), start);
        if (after != native_rows->starts.begin()) { native_rows_used = true; return *std::prev(after); }
        return {};
    }
    if (native_rows_pending) return {};
    native_rows_pending = true;
    native_rows_requested_source=retain_source();native_rows_requested_style=style;
    native_rows_requested_line=line;
    native_rows_requested_terminated=read(snapshot.get(),line.end-1,line.end)=="\n";
    native_rows_cancel=std::make_shared<std::atomic_bool>(false);
    g_object_set_data(G_OBJECT(view), "hickory-test-native-result", GINT_TO_POINTER(1));
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *answer, gpointer) {
        auto *task = G_TASK(answer); auto &request = *static_cast<NativeRowsRequest *>(g_task_get_task_data(task));
        std::unique_ptr<NativeRowsResult> result(static_cast<NativeRowsResult *>(g_task_propagate_pointer(task, nullptr)));
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget) { if (g_getenv("HICKORY_EDITOR_TRACE_LAYOUT") || g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("NATIVE_ROWS widget-gone\n"); return; }
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor) {
            const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep(GTK_WIDGET(g_object_ref(editor->root)), g_object_unref);
            editor->native_rows_pending = false;
            editor->native_rows_dirty = true;
            editor->native_rows_requested_source.reset();editor->native_rows_requested_style.reset();editor->native_rows_cancel.reset();
            auto current = NativeRowsStyle::capture(editor->view);
            const bool source_matches = hick_editor_snapshot_matches(request.source.get(), editor->published_snapshot());
            const bool style_matches = current && request.style->same(*current);
            if (g_getenv("HICKORY_EDITOR_TRACE_LAYOUT") || g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("NATIVE_ROWS result=%d source=%d style=%d cancelled=%d\n", bool(result), source_matches, style_matches,request.cancel->load(std::memory_order_relaxed));
            if (result && !request.cancel->load(std::memory_order_relaxed) && current && !editor->code_wrap && !editor->prose_wrap
                && style_matches && source_matches && !editor->installing && !editor->grouping && !editor->pending
                && !editor->preediting && !editor->ime_checkpoint) {
                editor->native_rows_source = std::move(request.source); editor->native_rows_style = request.style;
                editor->native_rows_line = request.line; editor->native_rows = std::move(result);
                editor->native_rows_used = false; editor->native_rows_dirty = true;
                g_object_set_data(G_OBJECT(editor->view), "hickory-test-native-rows", GSIZE_TO_POINTER(editor->native_rows->starts.size()+1));
                g_object_set_data(G_OBJECT(editor->view), "hickory-test-native-complete", GINT_TO_POINTER(editor->native_rows->context_complete ? 2 : 1));
                g_object_set_data_full(G_OBJECT(editor->view), "hickory-test-native-hash", g_strdup(editor->native_rows->audit_hash.c_str()),g_free);
                g_object_set_data(G_OBJECT(editor->view), "hickory-test-native-result", GINT_TO_POINTER(2));
            }
#if GTK_CHECK_VERSION(4, 22, 0)
            if (editor->accessible_native_rows_waiting) {
                editor->accessible_native_rows_waiting=false;
                editor->accessibility_changed();
            }
#endif
            editor->schedule_scroll();
        }
        g_object_unref(widget);
    }, nullptr);
    g_task_set_task_data(task, new NativeRowsRequest(retain_source(), view, line, std::move(style),native_rows_cancel), +[](gpointer value) { delete static_cast<NativeRowsRequest *>(value); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *) {
        const auto &request = *static_cast<NativeRowsRequest *>(data); const auto &style = *request.style;
        const auto cancelled=[&] { return request.cancel->load(std::memory_order_relaxed); };
        const auto checkpoint=[&](size_t rows) {
            if (cancelled()) return false;
            if (rows==64 && !request.barrier.empty() && !g_file_test(request.barrier.c_str(),G_FILE_TEST_EXISTS)) {
                if (!g_file_set_contents(request.barrier.c_str(),"64",2,nullptr)) return false;
                const auto until=g_get_monotonic_time()+5*G_TIME_SPAN_SECOND;
                while (!cancelled() && g_get_monotonic_time()<until) g_usleep(1000);
                if (cancelled()) { const auto marker=request.barrier+".cancelled";g_file_set_contents(marker.c_str(),"64",2,nullptr); }
                return false;
            }
            return !cancelled();
        };
        const auto began=g_get_monotonic_time();
        const auto stage=[&](const char *name) { if(g_getenv("HICKORY_EDITOR_TRACE_LAYOUT")) g_printerr("NATIVE_STAGE name=%s elapsed_us=%" G_GINT64_FORMAT "\n",name,g_get_monotonic_time()-began); };
        stage("begin");
        const auto finish=[&](std::unique_ptr<NativeRowsResult> result) {
            if (cancelled()) result.reset();
            if (result) {
            auto *hash=g_checksum_new(G_CHECKSUM_SHA256);
            for(size_t n=0;n<result->starts.size();++n) {
                g_checksum_update(hash,reinterpret_cast<const guchar *>(&result->starts[n]),sizeof(result->starts[n]));
                g_checksum_update(hash,reinterpret_cast<const guchar *>(&result->origins[n]),sizeof(result->origins[n]));
                g_checksum_update(hash,reinterpret_cast<const guchar *>(&result->ascents[n]),sizeof(result->ascents[n]));
                const auto mark=result->weak_marks[n].second;g_checksum_update(hash,reinterpret_cast<const guchar *>(&mark),sizeof(mark));
            }
            result->audit_hash=g_checksum_get_string(hash);g_checksum_free(hash);
        }
        if (cancelled()) result.reset();
        if (g_getenv("HICKORY_EDITOR_TRACE_LAYOUT")) g_printerr("NATIVE_ROWS worker-end cancelled=%d rows=%zu capacity=%zu scalarRows=%zu scalarCapacity=%zu\n",cancelled(),result ? result->starts.size() : 0,result ? result->starts.capacity() : 0,result ? result->scalar_rows.size() : 0,result ? result->scalar_rows.capacity() : 0);
        stage("rows-collected");
        g_task_return_pointer(task, result.release(), +[](gpointer value) { delete static_cast<NativeRowsResult *>(value); });
        };
        if (cancelled()) { finish({});return; }
        std::unique_ptr<NativeRowsResult> result;
        HickEditorRange byte_range;
        if (hick_editor_utf8_range(request.source.get(), request.line.start, request.line.end, &byte_range) == HICK_EDITOR_OK
            && byte_range.end - byte_range.start <= G_MAXINT) {
            const auto text = read(request.source.get(), request.line.start, request.line.end);
            if (text) {
                Projection projection(request.line.start);
                projection.text.reserve(text->size());projection.boundaries.reserve(size_t(g_utf8_strlen(text->data(),text->size()))+1);
                projection.append(*text); stage("projected");
                if (cancelled() || projection.text.size()>G_MAXINT) { finish({});return; }
                size_t range_byte=0;unsigned range_scalar=0;
                const auto append_range=[&](size_t base,const PangoLayoutLine *line) {
                    if (line->start_index<0 || line->length<0 || base>projection.text.size()
                        || size_t(line->start_index)>projection.text.size()-base) return false;
                    const auto first=base+size_t(line->start_index);
                    if (first<range_byte || size_t(line->length)>projection.text.size()-first) return false;
                    const auto advance=[&](size_t target) {
                        while(range_byte<target) { range_byte=size_t(g_utf8_next_char(projection.text.data()+range_byte)-projection.text.data());++range_scalar; }
                        return range_scalar;
                    };
                    const auto begin=advance(first);const auto end=advance(first+size_t(line->length));
                    result->scalar_rows.emplace_back(begin,end);return true;
                };
                const std::unique_ptr<PangoFontMap, decltype(&g_object_unref)> map(pango_cairo_font_map_new_for_font_type(style.type), g_object_unref);
                if (map) {
                    pango_cairo_font_map_set_resolution(PANGO_CAIRO_FONT_MAP(map.get()), style.dpi);
                    const std::unique_ptr<PangoContext, decltype(&g_object_unref)> context(pango_font_map_create_context(map.get()), g_object_unref);
                    pango_context_set_font_description(context.get(), style.font.get());
                    pango_context_set_language(context.get(), pango_language_from_string(style.language.c_str()));
                    pango_context_set_base_dir(context.get(), style.direction); pango_context_set_base_gravity(context.get(), style.gravity);
                    pango_context_set_gravity_hint(context.get(), style.hint); pango_context_set_round_glyph_positions(context.get(), style.round);
                    if (style.matrix) pango_context_set_matrix(context.get(), &*style.matrix);
                    pango_cairo_context_set_font_options(context.get(), style.options.get());
                    if (!style.indent && !g_getenv("HICKORY_NATIVE_FORCE_GENERAL") && simple_native_ltr_paragraph(projection.text)) {
                        result=std::make_unique<NativeRowsResult>();result->direction=PANGO_DIRECTION_LTR;
                        result->scalar_length=unsigned(projection.boundaries.size()-1);
                        size_t byte=0,scalar=0;int64_t origin=0;
                        const bool complete=visit_native_paragraph_rows(projection.text,context.get(),style.width,style.indent,style.wrap,style.tabs.get(),
                            [&](size_t base,const PangoLayoutLine *line) {
                                if (cancelled() || !append_range(base,line)) return false;
                                const auto target=base+size_t(line->start_index);
                                while(byte<target) { byte=size_t(g_utf8_next_char(projection.text.data()+byte)-projection.text.data());++scalar; }
                                PangoRectangle logical;pango_layout_line_get_extents(const_cast<PangoLayoutLine *>(line),nullptr,&logical);
                                const int64_t ascent=-int64_t(logical.y);
                                const bool valid=logical.height>0 && ascent>=0 && ascent<=G_MAXINT && origin<=INT64_MAX-logical.height;
                                result->starts.push_back(projection.boundaries.at(scalar));result->origins.push_back(origin);
                                result->ascents.push_back(valid ? int(ascent) : 0);if(valid) origin+=logical.height;
                                result->weak_marks.emplace_back(projection.boundaries.at(scalar),0x200e);
                                return valid && checkpoint(result->starts.size());
                            });
                        result->context_complete=complete;result->scalar_rows_complete=complete;
                        if(g_getenv("HICKORY_EDITOR_TRACE_LAYOUT")) g_printerr("NATIVE_SHARED_ROWS count=%zu complete=%d\n",result->starts.size(),complete);
                        finish(std::move(result));return;
                    }
                    const std::unique_ptr<PangoLayout, decltype(&g_object_unref)> layout(pango_layout_new(context.get()), g_object_unref);
                    pango_layout_set_text(layout.get(), projection.text.c_str(), projection.text.size());
                    pango_layout_set_width(layout.get(), style.width * PANGO_SCALE); pango_layout_set_indent(layout.get(), style.indent * PANGO_SCALE);
                    pango_layout_set_tabs(layout.get(), style.tabs.get());
                    pango_layout_set_wrap(layout.get(), style.wrap == GTK_WRAP_CHAR ? PANGO_WRAP_CHAR : style.wrap == GTK_WRAP_WORD ? PANGO_WRAP_WORD : PANGO_WRAP_WORD_CHAR);
                    const auto attrs=native_item_attributes(projection.text,projection.boundaries.size()-1,pango_context_get_language(context.get()),cancelled);
                    if(!attrs) {finish({});return;}
                    pango_layout_set_attributes(layout.get(),attrs.get());
                    result = std::make_unique<NativeRowsResult>();
                    result->scalar_length=unsigned(projection.boundaries.size()-1);
                    result->direction = pango_layout_get_direction(layout.get(), 0); stage("pango-shaped");
                    if (cancelled()) { finish({});return; }
                    // Resolve FSI direction from direct contents only: nested
                    // isolates cannot supply its first strong character (P2/P3).
                    struct IsolateScan { size_t fsi; bool decided; size_t start; };
                    std::vector<std::pair<size_t, gunichar>> fsi;
                    std::vector<IsolateScan> scans; size_t index = 0;
                    std::vector<gunichar> characters;
                    std::vector<PangoBidiType> original;
                    std::vector<size_t> matching;
                    for (const char *at = projection.text.data(); at < projection.text.data() + projection.text.size(); at = g_utf8_next_char(at), ++index) {
                        if (!(index%1024) && cancelled()) { finish({});return; }
                        const auto c = g_utf8_get_char(at);
                        characters.push_back(c); original.push_back(pango_bidi_type_for_unichar(c)); matching.push_back(size_t(-1));
                        if (c == 0x2066 || c == 0x2067 || c == 0x2068) {
                            const auto slot = c == 0x2068 ? fsi.size() : size_t(-1);
                            if (c == 0x2068) fsi.emplace_back(index, 0x2066);
                            scans.push_back({slot, false, index});
                        } else if (c == 0x2069) {
                            if (!scans.empty()) { matching[scans.back().start] = index; scans.pop_back(); }
                        }
                        else if (!scans.empty() && scans.back().fsi != size_t(-1) && !scans.back().decided) {
                            const auto type = pango_bidi_type_for_unichar(c);
                            if (type == PANGO_BIDI_TYPE_L || type == PANGO_BIDI_TYPE_R || type == PANGO_BIDI_TYPE_AL) {
                                fsi[scans.back().fsi].second = type == PANGO_BIDI_TYPE_L ? 0x2066 : 0x2067;
                                scans.back().decided = true;
                            }
                        }
                    }
                    struct Status { unsigned level; gunichar control; bool isolate; };
                    std::vector<Status> stack{{result->direction == PANGO_DIRECTION_RTL ? 1u : 0u, 0, false}};
                    size_t overflow_isolates = 0, overflow_embeddings = 0, valid_isolates = 0, fsi_index = 0, context_bytes = 0;
                    std::vector<unsigned> levels(characters.size(), stack.front().level);
                    auto types = original;
                    const auto overridden = [](PangoBidiType type, gunichar control) {
                        return control == 0x202d ? PANGO_BIDI_TYPE_L : control == 0x202e ? PANGO_BIDI_TYPE_R : type;
                    };
                    index = 0;
                    for (const char *at = projection.text.data(); at < projection.text.data() + projection.text.size(); at = g_utf8_next_char(at), ++index) {
                        if (!(index%1024) && cancelled()) { finish({});return; }
                        const auto authored = g_utf8_get_char(at);
                        const auto c = authored == 0x2068 ? fsi.at(fsi_index++).second : authored;
                        bool changed = false;
                        levels[index] = stack.back().level;
                        types[index] = overridden(original[index], stack.back().control);
                        const bool embedding = c == 0x202a || c == 0x202b || c == 0x202d || c == 0x202e;
                        const bool isolate = c == 0x2066 || c == 0x2067;
                        if (embedding || isolate) {
                            const bool right = c == 0x202b || c == 0x202e || c == 0x2067;
                            const auto level = right ? (stack.back().level + 1) | 1u : (stack.back().level + 2) & ~1u;
                            if (level <= 125 && !overflow_isolates && !overflow_embeddings) {
                                stack.push_back({level, c, isolate}); if (isolate) ++valid_isolates;
                            } else if (isolate) ++overflow_isolates;
                            else if (!overflow_isolates) ++overflow_embeddings;
                            changed = true;
                        } else if (c == 0x2069) {
                            if (overflow_isolates) --overflow_isolates;
                            else if (valid_isolates) {
                                overflow_embeddings = 0;
                                while (!stack.back().isolate) stack.pop_back();
                                stack.pop_back(); --valid_isolates;
                            }
                            levels[index] = stack.back().level;
                            types[index] = overridden(original[index], stack.back().control);
                            changed = true;
                        } else if (c == 0x202c) {
                            if (!overflow_isolates) {
                                if (overflow_embeddings) --overflow_embeddings;
                                else if (stack.size() > 1 && !stack.back().isolate) stack.pop_back();
                            }
                            changed = true;
                        }
                        if (original[index] == PANGO_BIDI_TYPE_B) { levels[index] = stack.front().level; types[index] = original[index]; }
                        if (changed) {
                            std::string controls;
                            for (size_t n = 1; n < stack.size(); ++n) {
                                char encoded[7] = {}; const auto length = g_unichar_to_utf8(stack[n].control, encoded); controls.append(encoded, length);
                            }
                            context_bytes += controls.size();
                            if (context_bytes > 1024 * 1024 || result->contexts.size() >= 16384) {
                                result->contexts.clear(); result->context_complete = false;
                            } else if (result->context_complete) {
                                result->contexts.push_back({projection.boundaries.at(index + 1), std::move(controls), !overflow_isolates && !overflow_embeddings});
                            }
                        }
                    }
                    stage("explicit-context");
                    if (cancelled()) { finish({});return; }
                    // X9 level runs, joined only across a matching isolate/PDI.
                    // W1 is evaluated in that sequence order before recording
                    // the strong predecessor used by W2 (AL differs from R).
                    const auto removed = [](PangoBidiType type) {
                        return type == PANGO_BIDI_TYPE_RLE || type == PANGO_BIDI_TYPE_LRE || type == PANGO_BIDI_TYPE_RLO
                            || type == PANGO_BIDI_TYPE_LRO || type == PANGO_BIDI_TYPE_PDF || type == PANGO_BIDI_TYPE_BN;
                    };
                    std::vector<size_t> retained;
                    std::vector<size_t> run_of(characters.size(), size_t(-1));
                    struct Run { size_t begin; size_t end; size_t next = size_t(-1); bool incoming = false; };
                    std::vector<Run> runs;
                    for (size_t n = 0; n < characters.size(); ++n) if (!removed(original[n])) {
                        if (retained.empty() || levels[retained.back()] != levels[n]) runs.push_back({retained.size(), retained.size()});
                        run_of[n] = runs.size() - 1; retained.push_back(n); runs.back().end = retained.size();
                    }
                    const auto initiator = [](gunichar c) { return c == 0x2066 || c == 0x2067 || c == 0x2068; };
                    for (size_t n = 0; n < runs.size(); ++n) {
                        const auto last = retained[runs[n].end - 1];
                        if (initiator(characters[last]) && matching[last] != size_t(-1)) {
                            const auto next = run_of[matching[last]];
                            if (next != n && next != size_t(-1) && retained[runs[next].begin] == matching[last]) {
                                runs[n].next = next; runs[next].incoming = true;
                            }
                        }
                    }
                    std::vector<std::pair<size_t, size_t>> bracket_pairs;
                    for (size_t first = 0; first < runs.size(); ++first) if (!runs[first].incoming) {
                        std::vector<std::pair<size_t, FriBidiBracketType>> open;
                        bool overflow = false;
                        for (auto run = first; run != size_t(-1); run = runs[run].next) {
                            for (size_t p = runs[run].begin; p < runs[run].end; ++p) {
                                const auto n = retained[p];
                                if (types[n] != PANGO_BIDI_TYPE_ON || overflow) continue;
                                const auto bracket = fribidi_get_bracket(characters[n]);
                                if (!bracket) continue;
                                if (FRIBIDI_IS_BRACKET_OPEN(bracket)) {
                                    if (open.size() == FRIBIDI_BIDI_MAX_NESTED_BRACKET_PAIRS) { overflow = true; continue; }
                                    open.emplace_back(n, bracket);
                                } else {
                                    for (size_t k = open.size(); k > 0; --k) {
                                        if (FRIBIDI_BRACKET_ID(open[k-1].second) == FRIBIDI_BRACKET_ID(bracket)
                                            && levels[open[k-1].first] == levels[n]) {
                                            bracket_pairs.emplace_back(open[k-1].first, n); open.resize(k-1); break;
                                        }
                                    }
                                }
                            }
                        }
                    }
                    std::sort(bracket_pairs.begin(), bracket_pairs.end());
                    const auto direction = [](unsigned level) { return level % 2 ? PANGO_BIDI_TYPE_R : PANGO_BIDI_TYPE_L; };
                    std::vector<PangoBidiType> preceding(characters.size(), direction(stack.front().level));
                    std::vector<bool> assigned(characters.size(), false);
                    for (size_t first = 0; first < runs.size(); ++first) if (!runs[first].incoming) {
                        const auto begin = runs[first].begin;
                        const auto sos = direction(std::max(levels[retained[begin]], begin ? levels[retained[begin - 1]] : stack.front().level));
                        auto previous = sos; auto strong = sos;
                        for (auto run = first; run != size_t(-1); run = runs[run].next) {
                            for (size_t p = runs[run].begin; p < runs[run].end; ++p) {
                                const auto n = retained[p]; auto type = types[n];
                                if (type == PANGO_BIDI_TYPE_NSM) {
                                    type = previous == PANGO_BIDI_TYPE_LRI || previous == PANGO_BIDI_TYPE_RLI
                                        || previous == PANGO_BIDI_TYPE_FSI || previous == PANGO_BIDI_TYPE_PDI ? PANGO_BIDI_TYPE_ON : previous;
                                }
                                previous = type; preceding[n] = strong; assigned[n] = true;
                                if (type == PANGO_BIDI_TYPE_L || type == PANGO_BIDI_TYPE_R || type == PANGO_BIDI_TYPE_AL) strong = type;
                            }
                        }
                    }
                    auto nearest = direction(stack.front().level);
                    for (size_t n = characters.size(); n-- > 0;) {
                        if (assigned[n]) nearest = preceding[n]; else preceding[n] = nearest;
                    }
                    // Ask the whole native layout for each opener's resolved
                    // direction; this includes N0's numeric and bracket context.
                    std::vector<std::tuple<size_t, size_t, unsigned>> resolved_runs;
                    if (!bracket_pairs.empty()) for (auto *lines = pango_layout_get_lines_readonly(layout.get()); lines; lines = lines->next) {
                        const auto *line = static_cast<PangoLayoutLine *>(lines->data);
                        for (auto *run = line->runs; run; run = run->next) {
                            const auto *item = static_cast<PangoGlyphItem *>(run->data)->item;
                            resolved_runs.emplace_back(size_t(item->offset), size_t(item->offset + item->length), unsigned(item->analysis.level));
                        }
                    }
                    std::sort(resolved_runs.begin(), resolved_runs.end());
                    std::vector<gunichar> bracket_marks; size_t run_index = 0, bracket_byte = 0, bracket_scalar = 0;
                    for (const auto &[opened, closed] : bracket_pairs) {
                        while (bracket_scalar < opened) { bracket_byte += g_utf8_next_char(projection.text.data() + bracket_byte) - (projection.text.data() + bracket_byte); ++bracket_scalar; }
                        while (run_index < resolved_runs.size() && std::get<1>(resolved_runs[run_index]) <= bracket_byte) ++run_index;
                        if (run_index == resolved_runs.size() || std::get<0>(resolved_runs[run_index]) > bracket_byte) {
                            result->context_complete = false; bracket_marks.push_back(0x200e);
                        } else bracket_marks.push_back(std::get<2>(resolved_runs[run_index]) % 2 ? 0x200f : 0x200e);
                    }
                    size_t next_pair = 0, prefix_bytes = 0;
                    std::map<size_t, size_t> active_brackets;
                    std::multimap<size_t, size_t> closing_brackets;
                    stage("bidi-prepared");
                    if (cancelled()) { finish({});return; }
                    int64_t global_origin = 0;
                    size_t byte = 0, scalar = 0;
                    for (auto *lines = pango_layout_get_lines_readonly(layout.get()); lines; lines = lines->next) {
                        const auto *line = static_cast<PangoLayoutLine *>(lines->data);
                        if (!append_range(0,line)) { finish({});return; }
                        while (byte < size_t(line->start_index)) { const auto *at = projection.text.data() + byte; byte += g_utf8_next_char(at) - at; ++scalar; }
                        while (next_pair < bracket_pairs.size() && bracket_pairs[next_pair].first < scalar) {
                            const auto [opened, closed] = bracket_pairs[next_pair];
                            if (closed >= scalar) {
                                active_brackets.emplace(opened, next_pair);
                                closing_brackets.emplace(closed, opened);
                            }
                            ++next_pair;
                        }
                        while (!closing_brackets.empty() && closing_brackets.begin()->first < scalar) {
                            active_brackets.erase(closing_brackets.begin()->second);
                            closing_brackets.erase(closing_brackets.begin());
                        }
                        std::string brackets;
                        if (result->context_complete) for (const auto &[opened, pair] : active_brackets) {
                            char encoded[7] = {};
                            auto length = g_unichar_to_utf8(bracket_marks[pair], encoded); brackets.append(encoded, length);
                            length = g_unichar_to_utf8(characters[opened], encoded); brackets.append(encoded, length);
                        }
                        prefix_bytes += brackets.size();
                        if (prefix_bytes > 1024 * 1024) { result->context_complete = false; brackets.clear(); }
                        result->bracket_prefixes.push_back(std::move(brackets));
                        result->starts.push_back(projection.boundaries.at(scalar));
                        PangoRectangle logical; pango_layout_line_get_extents(const_cast<PangoLayoutLine *>(line), nullptr, &logical);
                        const int64_t ascent=-int64_t(logical.y);
                        const bool valid=logical.height>0 && ascent>=0 && ascent<=G_MAXINT && global_origin<=INT64_MAX-logical.height;
                        if (!valid) result->context_complete=false;
                        result->origins.push_back(global_origin);
                        result->ascents.push_back(valid ? int(ascent) : 0);
                        if (valid) global_origin+=logical.height;
                        const auto strong = scalar < preceding.size() ? preceding[scalar] : direction(stack.front().level);
                        result->weak_marks.emplace_back(projection.boundaries.at(scalar), strong == PANGO_BIDI_TYPE_AL ? 0x061c
                            : strong == PANGO_BIDI_TYPE_L ? 0x200e : 0x200f);
                        if (!checkpoint(result->starts.size())) { finish({});return; }
                    }
                    result->scalar_rows_complete=true;
                }
            }
        }
        finish(std::move(result));
    });
    g_object_unref(task);
    return {};
}

void Editor::apply_native_row_direction() {
    GtkTextIter first, last; gtk_text_buffer_get_bounds(buffer, &first, &last);
    if (native_rows_direction) {
        bool found = false;
        struct Search { GtkTextTag *tag; bool &found; } search{native_rows_direction, found};
        auto *table = gtk_text_buffer_get_tag_table(buffer);
        gtk_text_tag_table_foreach(table, +[](GtkTextTag *tag, gpointer value) {
            auto &search = *static_cast<Search *>(value); search.found |= tag == search.tag;
        }, &search);
        if (!found) gtk_text_tag_table_add(table, native_rows_direction);
        gtk_text_buffer_remove_tag(buffer, native_rows_direction, &first, &last);
    }
    if (!native_context_prefix) return;
    if (!native_rows_direction) {
        native_rows_direction = gtk_text_buffer_create_tag(buffer, nullptr, "editable", FALSE, "size", 0, nullptr);
        g_object_set_data_full(G_OBJECT(view), "hickory-native-context-tag", g_object_ref(native_rows_direction), g_object_unref);
    }
    int rise = 0;
    if (native_rows && native_rows_source && hick_editor_snapshot_matches(native_rows_source.get(), snapshot.get())) {
        const auto row = std::lower_bound(native_rows->starts.begin(), native_rows->starts.end(), boundaries.front());
        if (row != native_rows->starts.end() && *row == boundaries.front()) {
            const auto index = size_t(row-native_rows->starts.begin());
            const int phase = int(native_rows->origins.at(index) % PANGO_SCALE);
            if (phase) {
                int ascent=native_rows->ascents.at(index);
                const auto next=index+1<native_rows->starts.size() ? native_rows->starts[index+1] : boundaries.back();
                const auto edge=std::lower_bound(boundaries.begin()+native_context_prefix,boundaries.end(),next);
                const auto count=size_t(edge-boundaries.begin());
                if(edge!=boundaries.end() && count<=4096) {
                    GtkTextIter end;gtk_text_buffer_get_iter_at_offset(buffer,&end,int(count));
                    const std::unique_ptr<char,decltype(&g_free)> text(gtk_text_buffer_get_text(buffer,&first,&end,TRUE),g_free);
                    const auto style=NativeRowsStyle::capture(view);
                    if(text && style && native_rows_style && native_rows_style->same(*style)) {
                        const std::unique_ptr<PangoLayout,decltype(&g_object_unref)> layout(pango_layout_new(gtk_text_view_get_ltr_context(view)),g_object_unref);
                        pango_layout_set_text(layout.get(),text.get(),-1);pango_layout_set_width(layout.get(),style->width*PANGO_SCALE);pango_layout_set_indent(layout.get(),style->indent*PANGO_SCALE);pango_layout_set_tabs(layout.get(),style->tabs.get());
                        pango_layout_set_wrap(layout.get(),style->wrap==GTK_WRAP_CHAR ? PANGO_WRAP_CHAR : style->wrap==GTK_WRAP_WORD ? PANGO_WRAP_WORD : PANGO_WRAP_WORD_CHAR);
                        const std::unique_ptr<PangoAttrList,decltype(&pango_attr_list_unref)> attrs(pango_attr_list_new(),pango_attr_list_unref);
                        auto *size=pango_attr_size_new(0);size->start_index=0;size->end_index=unsigned(g_utf8_offset_to_pointer(text.get(),native_context_prefix)-text.get());pango_attr_list_insert(attrs.get(),size);pango_layout_set_attributes(layout.get(),attrs.get());
                        if(auto *line=pango_layout_get_line_readonly(layout.get(),0)) {
                            PangoRectangle logical;pango_layout_line_get_extents(line,nullptr,&logical);const auto measured=-int64_t(logical.y);
                            if(measured>=0 && measured<=G_MAXINT-phase) {
                                ascent=int(measured);
                                if(g_getenv("HICKORY_EDITOR_TRACE_LAYOUT"))g_printerr("NATIVE_PREFIX_METRICS chars=%zu cached=%d measured=%d\n",count,native_rows->ascents.at(index),ascent);
                            }
                        }
                    }
                }
                rise=ascent+phase;
            }
            if (g_getenv("HICKORY_EDITOR_TRACE_LAYOUT")) g_printerr("NATIVE_PHASE source=%zu phase=%d ascent=%d rise=%d\n",boundaries.front(),phase,native_rows->ascents.at(index),rise);
        }
    }
    g_object_set(native_rows_direction, "rise", rise, nullptr);
    gtk_text_buffer_get_iter_at_offset(buffer, &last, int(native_context_prefix));
    gtk_text_buffer_apply_tag(buffer, native_rows_direction, &first, &last);
}

bool Editor::reconcile_native_rows() {
    if (preediting || ime_checkpoint || pending || grouping || installing || positioning || primary_selecting || boundaries.empty()) return false;
    const auto aligned = native_row_start(boundaries.front());
    if (!native_rows_dirty) return false;
    native_rows_dirty = false;
    if (!aligned) return false;
    if (g_getenv("HICKORY_EDITOR_TRACE_LAYOUT") || g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("WEAK_CONTEXT reproject old=%zu aligned=%zu\n", boundaries.front(), *aligned);
    const auto selected = selection();
    const auto end = hick_editor_utf16_length(snapshot.get());
    if (selected.caret == end && boundaries.back() == end
        && gtk_adjustment_get_value(vertical) >= gtk_adjustment_get_upper(vertical) - gtk_adjustment_get_page_size(vertical) - 1) {
        size_t row;
        if (hick_editor_line_at(snapshot.get(), end, &row) == HICK_EDITOR_OK)
            return show(row, end, selected.anchor, whole_selection);
    }
    auto [reading, position] = reading_position();
    const auto checkpoint=std::move(native_checkpoint_reading);native_checkpoint_reading.reset();
    const bool restored=checkpoint && hick_editor_snapshot_matches(checkpoint->source.get(),snapshot.get())
        && checkpoint->version==selection_version && checkpoint->selected.anchor==selected.anchor && checkpoint->selected.caret==selected.caret
        && native_rows_style && checkpoint->style->same(*native_rows_style);
    if(restored) {
        reading=checkpoint->reading.first;position=checkpoint->reading.second;
        if(g_getenv("HICKORY_EDITOR_TRACE_LAYOUT"))g_printerr("NATIVE_CHECKPOINT restored=1 source=%zu inset=%d\n",reading,position.inset);
    } else {
        const auto caret = canonical_native_boundary(boundaries, native_context_prefix, selected.caret);
        if (caret != boundaries.end() && *caret == selected.caret) {
            GtkTextIter point; gtk_text_buffer_get_iter_at_offset(buffer, &point, int(caret-boundaries.begin()));
            GdkRectangle glyph, visible; gtk_text_view_get_cursor_locations(view,&point,&glyph,nullptr);
            gtk_text_view_get_visible_rect(view, &visible);
            // Preserve a visible authored caret at its current pixel inset
            // when global rows replace provisional native wrapping.
            if (glyph.y >= visible.y && glyph.y + glyph.height <= visible.y + visible.height) {
                reading = selected.caret; position.inset = visible.y - glyph.y; position.display_row = true; position.caret_geometry = true;
            }
        }
    }
    size_t row;
    if (hick_editor_line_at(snapshot.get(), reading, &row) != HICK_EDITOR_OK) return false;
    return show(row, reading, std::nullopt, whole_selection, position, selected, *aligned);
}

void Editor::schedule_scroll() {
    if (scroll_idle)
        return;
    scroll_idle = g_idle_add(+[](gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        editor.scroll_idle = 0;
        editor.synchronize_scroll();
        return G_SOURCE_REMOVE;
    }, this);
}

void Editor::synchronize_scroll() {
    if (preediting)
        return;
    if (prose_scroll_source && !hick_editor_snapshot_matches(prose_scroll_source.get(), snapshot.get())) cancel_prose_scroll();
    if (!grouping && !pending) {
        if (native_window_recheck) { reproject_prose(); return; }
        if (auto column = std::exchange(deferred_column, std::nullopt)) { pan_horizontal(*column); return; }
        if (auto mode = std::exchange(deferred_wrap, std::nullopt))
            set_native_wrap(mode->native, mode->code, mode->prose);
        if (projection_dirty) {
            if (!reproject_prose()) return;
        }
        if (horizontal_row) configure_horizontal(*horizontal_row);
        if (std::exchange(wrap_dirty, false))
            refresh_wrap();
        if (auto row = std::exchange(deferred_source_row, std::nullopt)) {
            scroll_to_source_row(*row);
            return;
        }
    }
    if (reconcile_native_rows()) return;
    if (positioning) {
        if (finish_pointer_viewport()) return;
        // GTK's pending mark scroll validates changed paragraph heights. Let it
        // run before applying a precise pixel inset against those new heights.
        if (std::exchange(prose_scroll_pending, false)) { schedule_scroll(); return; }
        if (auto position = std::exchange(queued_viewport, std::nullopt)) apply_viewport(*position);
        previous_scroll = gtk_adjustment_get_value(vertical);
        positioning = false;
        prose_scroll_source.reset();
        if (native_rows_dirty) schedule_scroll();
        return;
    }
    if (installing || grouping || !gtk_widget_get_mapped(GTK_WIDGET(view)))
        return;

    mirror_horizontal();
    const auto y = gtk_adjustment_get_value(vertical);
    const auto old_y = std::exchange(previous_scroll, y);
    if (old_y == y)
        return;
    GdkRectangle visible;
    GtkTextIter iter;
    int top;
    gtk_text_view_get_visible_rect(view, &visible);
    gtk_text_view_get_line_at_y(view, &iter, visible.y, &top);
    GdkRectangle glyph;
    gtk_text_view_get_iter_location(view, &iter, &glyph);
    size_t row;
    if (hick_editor_line_at(snapshot.get(), boundaries.at(gtk_text_iter_get_offset(&iter)), &row) != HICK_EDITOR_OK)
        return;
    size_t first;
    if (hick_editor_line_at(snapshot.get(), boundaries.front(), &first) != HICK_EDITOR_OK)
        return;
    const auto edge = std::max(1, glyph.height) * 4;
    const auto remaining = gtk_adjustment_get_upper(vertical) - gtk_adjustment_get_page_size(vertical) - y;
    if (gtk_text_view_get_wrap_mode(view) != GTK_WRAP_NONE
        && (y > old_y ? remaining <= edge : y <= edge)
        && scroll_wrapped_slice(y > old_y, visible))
        return;
    const bool down = y > old_y && remaining <= edge && row > first + overscan_rows &&
                      boundaries.back() < hick_editor_utf16_length(snapshot.get());
    const bool up = y < old_y && y <= edge && first > 0 && row < first + overscan_rows;
    if ((up || down) && show(row, std::nullopt, std::nullopt, whole_selection,
                             viewport(std::max(0, visible.y - top))))
        return;
    configure_horizontal(row);
    installing = true;
    gtk_adjustment_set_value(rows, row);
    installing = false;
}

bool Editor::scroll_wrapped_slice(bool down, const GdkRectangle &visible) {
    const auto edge = down ? boundaries.back() : boundaries.front();
    size_t edge_row;
    HickEditorRange line;
    if (hick_editor_line_at(snapshot.get(), edge, &edge_row) != HICK_EDITOR_OK
        || hick_editor_line_utf16(snapshot.get(), edge_row, &line) != HICK_EDITOR_OK
        || edge <= line.start || edge >= line.end)
        return false;

    GtkTextIter top;
    gtk_text_view_get_iter_at_location(view, &top, 0, visible.y);
    if (!gtk_text_view_starts_display_line(view, &top))
        gtk_text_view_backward_display_line_start(view, &top);
    const auto offset = boundaries.at(gtk_text_iter_get_offset(&top));
    size_t row;
    if (hick_editor_line_at(snapshot.get(), offset, &row) != HICK_EDITOR_OK)
        return false;

    size_t start = edge - std::min(edge - line.start, initial_units / 2);
    if (down) {
        auto overlap = top;
        for (int i = 0; i < 8 && gtk_text_view_backward_display_line(view, &overlap); ++i) {}
        start = boundaries.at(gtk_text_iter_get_offset(&overlap));
        if (start <= boundaries.front())
            return false;
    }
    GdkRectangle glyph;
    gtk_text_view_get_iter_location(view, &top, &glyph);
    auto position = viewport(std::max(0, visible.y - glyph.y));
    position.display_row = true;
    return show(row, offset, std::nullopt, whole_selection, position, std::nullopt, start);
}

void Editor::scroll_to_source_row(size_t row) {
    cancel_prose_scroll();
    if (preediting || grouping || pending) {
        deferred_source_row = row;
        return;
    }
    deferred_source_row.reset();
    const auto count = hick_editor_line_count(snapshot.get());
    show(std::min(count - 1, row), std::nullopt, std::nullopt, whole_selection, viewport());
}
void Editor::cancel_prose_scroll() {
    native_checkpoint_reading.reset();
    if (!prose_scroll_source) return;
    prose_scroll_source.reset();
    prose_scroll_pending = false;
    positioning = false;
    queued_viewport.reset();
}

bool Editor::prose_current() const {
    return prose_endings && hick_editor_snapshot_matches(prose_endings->source.get(), snapshot.get());
}

bool Editor::set_prose_endings(std::shared_ptr<const ProseEndings> endings) {
    if (!endings || preediting || grouping || pending || installing ||
        !hick_editor_snapshot_matches(endings->source.get(), snapshot.get())) return false;
    prose_endings = std::move(endings);
    if (prose_wrap || projected_soft) {
        projection_dirty = true;
        schedule_scroll();
    }
    return true;
}

void Editor::retire_prose() {
    if (projected_soft && !prose_current()) {
        projection_dirty = true;
        schedule_scroll();
    }
}

std::pair<size_t, Viewport> Editor::reading_position() const {
    GtkTextIter anchor;
    auto position = queued_viewport;
    if (positioning) {
        gtk_text_buffer_get_iter_at_mark(buffer, &anchor, reveal_mark);
        if (!position) position = viewport();
    } else {
        GdkRectangle visible, glyph;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &anchor, horizontal_row ? visible.x : 0, visible.y);
        if (!horizontal_row && !gtk_text_view_starts_display_line(view, &anchor)) gtk_text_view_backward_display_line_start(view, &anchor);
        gtk_text_view_get_iter_location(view, &anchor, &glyph);
        position = viewport(std::max(0, visible.y - glyph.y));
        if (horizontal_row) position->horizontal = gtk_adjustment_get_value(native_horizontal) - glyph.x;
    }
    position->display_row = true;
    if (horizontal_row) position->source_column = boundaries.at(gtk_text_iter_get_offset(&anchor));
    return {boundaries.at(gtk_text_iter_get_offset(&anchor)), *position};
}

bool Editor::reproject_prose() {
    if (preediting || grouping || pending || installing) return false;
    const auto selected = selection();
    const auto [offset, position] = reading_position();
    size_t line;
    if (hick_editor_line_at(snapshot.get(), offset, &line) != HICK_EDITOR_OK
        || !show(line, offset, std::nullopt, whole_selection, position, selected)) return false;
    prose_scroll_source = retain_source();
    prose_scroll_pending = true;
    return true;
}

void Editor::set_native_wrap(GtkWrapMode mode, bool code, bool prose) {
    if (preediting || grouping || pending) {
        deferred_wrap = WrapMode{mode, code, prose};
        return;
    }
    deferred_wrap.reset();
    if (mode == gtk_text_view_get_wrap_mode(view) && code_wrap == code && prose_wrap == prose)
        return;
    horizontal_reference.reset();
    const bool was_horizontal = horizontal_row.has_value();
    remember_reading_position();
    clear_pointer_reading();
    if (prose_wrap != prose && (projected_soft || prose_current())) projection_dirty = true;
    code_wrap = code;
    prose_wrap = prose;
    if (!code) {
        code_source.reset();
        code_index.reset();
    }
    wrap_dirty = false;
    gtk_text_view_set_wrap_mode(view, mode);
    size_t source_row = 0;
    if (!boundaries.empty() && hick_editor_line_at(snapshot.get(), boundaries.front(), &source_row) == HICK_EDITOR_OK)
        configure_horizontal(source_row);
    if (horizontal_row && queued_viewport && mode == GTK_WRAP_NONE) {
        GtkTextIter mark;
        gtk_text_buffer_get_iter_at_mark(buffer, &mark, reveal_mark);
        const auto source = boundaries.at(gtk_text_iter_get_offset(&mark));
        queued_viewport->source_column = source;
        HickEditorRange row{};
        if (hick_editor_line_utf16(snapshot.get(), *horizontal_row, &row) == HICK_EDITOR_OK) {
            const bool old = std::exchange(installing, true);
            gtk_adjustment_set_value(columns, double(source - row.start));
            installing = old;
        }
    }
    if ((was_horizontal || horizontal_row) && queued_viewport) {
        GtkTextIter mark;
        gtk_text_buffer_get_iter_at_mark(buffer, &mark, reveal_mark);
        const auto reading = boundaries.at(gtk_text_iter_get_offset(&mark));
        auto position = *queued_viewport;
        if (mode == GTK_WRAP_NONE) position.source_column = reading;
        else position.source_column.reset();
        if (hick_editor_line_at(snapshot.get(), reading, &source_row) == HICK_EDITOR_OK &&
            show(source_row, reading, std::nullopt, whole_selection, position, selection())) return;
    }
    if (!projection_dirty) refresh_wrap();
    else schedule_scroll();
    if (positioning) {
        gtk_text_view_scroll_to_mark(view, reveal_mark, 0, TRUE, 0, 0);
        schedule_scroll();
    }
}

void Editor::prepare_code_wrap() {
    if (!code_wrap || hick_editor_snapshot_matches(code_source.get(), snapshot.get()))
        return;
    code_index.reset();
    code_source.reset();
    const auto length = hick_editor_utf16_length(snapshot.get());
    if (length <= 262'144) {
        code_source = retain_source();
        code_index.reset(hick_editor_code_wrap_index_snapshot(code_source.get(), 0, length));
        return;
    }
    if (code_wrap_pending)
        return;
    code_wrap_pending = true;
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *answer, gpointer) {
        auto *task = G_TASK(answer);
        auto &request = *static_cast<CodeWrapRequest *>(g_task_get_task_data(task));
        CodeIndex index(static_cast<HickEditorCodeWrapIndex *>(g_task_propagate_pointer(task, nullptr)),
                        hick_editor_code_wrap_index_close);
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget)
            return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor) {
            editor->code_wrap_pending = false;
            if (editor->code_wrap && hick_editor_snapshot_matches(editor->snapshot.get(), request.source.get())) {
                editor->code_source = std::move(request.source);
                editor->code_index = std::move(index);
            }
            if (editor->code_wrap) {
                editor->wrap_dirty = true;
                editor->schedule_scroll();
            }
        }
        g_object_unref(widget);
    }, nullptr);
    g_task_set_task_data(task, new CodeWrapRequest(view, retain_source()),
                        +[](gpointer request) { delete static_cast<CodeWrapRequest *>(request); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *) {
        const auto &request = *static_cast<CodeWrapRequest *>(data);
        auto *index = hick_editor_code_wrap_index_snapshot(request.source.get(), 0,
                                                         hick_editor_utf16_length(request.source.get()));
        g_task_return_pointer(task, index, +[](gpointer value) {
            hick_editor_code_wrap_index_close(static_cast<HickEditorCodeWrapIndex *>(value));
        });
    });
    g_object_unref(task);
}

void Editor::refresh_wrap() {
    if (!code_wrap && !prose_wrap && !code_tags[0] && !prose_tag)
        return;
    remember_reading_position();
    GtkTextIter first, last;
    gtk_text_buffer_get_bounds(buffer, &first, &last);
    if (code_tags[0]) {
        for (auto *tag : code_tags) {
            gtk_text_tag_changed(tag, TRUE);
            gtk_text_buffer_remove_tag(buffer, tag, &first, &last);
        }
    }
    if (prose_tag) {
        gtk_text_tag_changed(prose_tag, TRUE);
        gtk_text_buffer_remove_tag(buffer, prose_tag, &first, &last);
    }
    if (prose_wrap) { refresh_prose_wrap(); return; }
    if (!code_wrap || boundaries.empty())
        return;
    prepare_code_wrap();
    if (!code_index)
        return;
    size_t first_row, last_row;
    HickEditorRange head, tail;
    if (hick_editor_line_at(snapshot.get(), boundaries.front(), &first_row) != HICK_EDITOR_OK ||
        hick_editor_line_at(snapshot.get(), boundaries.back(), &last_row) != HICK_EDITOR_OK ||
        hick_editor_line_utf16(snapshot.get(), first_row, &head) != HICK_EDITOR_OK ||
        hick_editor_line_utf16(snapshot.get(), last_row, &tail) != HICK_EDITOR_OK)
        return;
    const auto start = head.start == boundaries.front() ? head.start : head.end;
    const auto end = tail.end <= boundaries.back() ? tail.end : tail.start;
    if (end <= start)
        return;
    if (!code_tags[0]) {
        for (auto &tag : code_tags)
            tag = gtk_text_buffer_create_tag(buffer, nullptr, "allow-breaks", FALSE, "insert-hyphens", FALSE, nullptr);
    }
    struct Tagging { Editor &editor; unsigned next = 0; } tagging{*this};
    hick_editor_code_wrap_visit_runs(code_index.get(), start, end, &tagging,
        +[](void *data, size_t start, size_t end) {
            auto &tagging = *static_cast<Tagging *>(data);
            auto &editor = tagging.editor;
            const auto lower = canonical_native_boundary(editor.boundaries, editor.native_context_prefix, start);
            const auto upper = std::lower_bound(lower, editor.boundaries.end(), end);
            if (upper == editor.boundaries.end() || *lower != start || *upper != end)
                return true;
            GtkTextIter first, last;
            gtk_text_buffer_get_iter_at_offset(editor.buffer, &first, int(lower - editor.boundaries.begin()));
            gtk_text_buffer_get_iter_at_offset(editor.buffer, &last, int(upper - editor.boundaries.begin()));
            gtk_text_buffer_apply_tag(editor.buffer, editor.code_tags[tagging.next++ % 2], &first, &last);
            return true;
        });
    for (auto *tag : code_tags) gtk_text_tag_changed(tag, TRUE);
}

void Editor::refresh_prose_wrap() {
    GdkRectangle visible;
    gtk_text_view_get_visible_rect(view, &visible);
    const auto room = visible.width - gtk_text_view_get_left_margin(view) - gtk_text_view_get_right_margin(view);
    if (room <= 0 || uint64_t(room) * PANGO_SCALE > std::numeric_limits<uint32_t>::max()) return;
    if (!prose_tag) prose_tag = gtk_text_buffer_create_tag(buffer, nullptr, "allow-breaks", FALSE, "insert-hyphens", FALSE, nullptr);
    GtkTextIter first;
    gtk_text_buffer_get_start_iter(buffer, &first);
    while (!gtk_text_iter_is_end(&first)) {
        auto end = first;
        gtk_text_iter_forward_to_line_end(&end);
        const auto begin_offset = gtk_text_iter_get_offset(&first), end_offset = gtk_text_iter_get_offset(&end);
        const auto after_offset = end_offset + (!gtk_text_iter_is_end(&end) ? 1 : 0);
        size_t line = 0, tail_line = 0;
        HickEditorRange source_row{}, tail_row{};
        const auto begin_source = boundaries[begin_offset];
        const auto soft_before = [&](size_t width) {
            return begin_source >= width && prose_current()
                && std::binary_search(prose_endings->starts.begin(), prose_endings->starts.end(), begin_source - width);
        };
        const bool clipped_head = begin_offset == 0 && (soft_before(1)
            || (soft_before(2) && read(snapshot.get(), begin_source - 2, begin_source) == "\r\n"));
        const bool complete = !clipped_head && size_t(after_offset) < boundaries.size()
            && hick_editor_line_at(snapshot.get(), begin_source, &line) == HICK_EDITOR_OK
            && hick_editor_line_utf16(snapshot.get(), line, &source_row) == HICK_EDITOR_OK
            && hick_editor_line_at(snapshot.get(), boundaries[end_offset], &tail_line) == HICK_EDITOR_OK
            && hick_editor_line_utf16(snapshot.get(), tail_line, &tail_row) == HICK_EDITOR_OK
            && source_row.start == begin_source && tail_row.end == boundaries[after_offset];
        if (complete && end_offset > begin_offset) {
            const std::unique_ptr<char, decltype(&g_free)> text(gtk_text_iter_get_slice(&first, &end), g_free);
            const std::string row(text.get());
            const std::unique_ptr<PangoLayout, decltype(&g_object_unref)> layout(
                gtk_widget_create_pango_layout(GTK_WIDGET(view), row.c_str()), g_object_unref);
            pango_layout_set_single_paragraph_mode(layout.get(), TRUE);
            pango_layout_set_auto_dir(layout.get(), TRUE);
            auto *tabs = gtk_text_view_get_tabs(view);
            pango_layout_set_tabs(layout.get(), tabs);
            if (tabs) pango_tab_array_free(tabs);
            std::vector<size_t> offsets{0};
            for (const char *at = row.c_str(); *at;) {
                at = g_utf8_next_char(at);
                offsets.push_back(size_t(at - row.c_str()));
            }
            std::vector<int> widths(offsets.size() - 1);
            std::vector<bool> measured(widths.size());
            bool valid = true;
            auto *native_line = pango_layout_get_line_readonly(layout.get(), 0);
            if (!native_line) valid = false;
            for (auto *run = native_line ? native_line->runs : nullptr; run; run = run->next) {
                auto *item = static_cast<PangoGlyphItem *>(run->data);
                const auto found = std::lower_bound(offsets.begin(), offsets.end(), size_t(item->item->offset));
                const auto index = size_t(found - offsets.begin());
                if (found == offsets.end() || *found != size_t(item->item->offset)
                    || index + item->item->num_chars > widths.size()
                    || offsets[index + item->item->num_chars] != size_t(item->item->offset + item->item->length)) { valid = false; break; }
                for (size_t at = index; at < index + item->item->num_chars; ++at) {
                    if (measured[at]) valid = false;
                    measured[at] = true;
                }
                pango_glyph_item_get_logical_widths(item, row.c_str(), widths.data() + index);
            }
            valid = valid && std::all_of(measured.begin(), measured.end(), [](bool value) { return value; });
            std::vector<uint32_t> advances{0};
            uint64_t total = 0;
            for (const auto width : widths) {
                if (width < 0 || (total += uint64_t(width)) > std::numeric_limits<uint32_t>::max()) { valid = false; break; }
                advances.push_back(uint32_t(total));
            }
            if (valid) {
                struct Measure { const std::vector<size_t> &offsets; const std::vector<uint32_t> &advances; } measure{offsets, advances};
                const std::unique_ptr<HickEditorWrap, decltype(&hick_editor_wrap_close)> wrapped(
                    hick_editor_wrap_prose(bytes(row), row.size(), uint32_t(room) * PANGO_SCALE, TRUE, &measure,
                        +[](void *context, size_t offset, uint32_t *width) -> bool {
                            const auto &measure = *static_cast<Measure *>(context);
                            const auto found = std::lower_bound(measure.offsets.begin(), measure.offsets.end(), offset);
                            if (found == measure.offsets.end() || *found != offset) return false;
                            *width = measure.advances[found - measure.offsets.begin()];
                            return true;
                        }), hick_editor_wrap_close);
                int attr_count = 0;
                const auto *attrs = pango_layout_get_log_attrs_readonly(layout.get(), &attr_count);
                for (size_t index = 0; index < hick_editor_wrap_count(wrapped.get()); ++index) {
                    HickEditorWrapRow visual{};
                    if (!hick_editor_wrap_row(wrapped.get(), index, &visual)) break;
                    const auto start = std::lower_bound(offsets.begin(), offsets.end(), visual.start);
                    auto stop = std::lower_bound(offsets.begin(), offsets.end(), visual.end);
                    if (start == offsets.end() || stop == offsets.end() || *start != visual.start || *stop != visual.end) continue;
                    // Leave edge graphemes untagged, keeping chosen boundary
                    // opportunities and preventing adjacent range merging.
                    auto last = size_t(stop - offsets.begin());
                    while (last > size_t(start - offsets.begin())) {
                        --last;
                        if (last < size_t(attr_count) && attrs[last].is_cursor_position) break;
                    }
                    auto first_grapheme_end = size_t(start - offsets.begin());
                    while (first_grapheme_end < last) {
                        ++first_grapheme_end;
                        if (first_grapheme_end < size_t(attr_count) && attrs[first_grapheme_end].is_cursor_position) break;
                    }
                    if (last <= first_grapheme_end) continue;
                    GtkTextIter tag_start, tag_end;
                    gtk_text_buffer_get_iter_at_offset(buffer, &tag_start, begin_offset + int(first_grapheme_end));
                    gtk_text_buffer_get_iter_at_offset(buffer, &tag_end, begin_offset + int(last));
                    gtk_text_buffer_apply_tag(buffer, prose_tag, &tag_start, &tag_end);
                }
            }
        }
        first = end;
        if (!gtk_text_iter_forward_char(&first)) break;
    }
    gtk_text_tag_changed(prose_tag, TRUE);
}

bool Editor::remember_reading_position() {
    if (positioning || installing || preediting || grouping || pending || !gtk_widget_get_mapped(GTK_WIDGET(view)))
        return false;
    GdkRectangle visible, glyph;
    GtkTextIter line;
    gtk_text_view_get_visible_rect(view, &visible);
    gtk_text_view_get_iter_at_location(view, &line, horizontal_row ? visible.x : 0, visible.y);
    if (!horizontal_row && !gtk_text_view_starts_display_line(view, &line))
        gtk_text_view_backward_display_line_start(view, &line);
    gtk_text_view_get_iter_location(view, &line, &glyph);
    gtk_text_buffer_move_mark(buffer, reveal_mark, &line);
    positioning = true;
    queued_viewport = viewport(visible.y - glyph.y);
    queued_viewport->display_row = true;
    if (horizontal_row) {
        queued_viewport->source_column = boundaries.at(gtk_text_iter_get_offset(&line));
        queued_viewport->horizontal = gtk_adjustment_get_value(native_horizontal) - glyph.x;
    }
    return true;
}
Checkpoint Editor::checkpoint() const {
    auto row = whole_selection ? std::optional{static_cast<size_t>(gtk_adjustment_get_value(rows))}
                               : std::nullopt;
    std::optional<std::pair<size_t, Viewport>> reading;
    if (!row && !positioning && gtk_widget_get_mapped(GTK_WIDGET(view))) {
        GdkRectangle visible, glyph;
        GtkTextIter first;
        gtk_text_view_get_visible_rect(view, &visible);
        gtk_text_view_get_iter_at_location(view, &first, visible.x, visible.y);
        const auto offset = size_t(gtk_text_iter_get_offset(&first));
        if (offset < boundaries.size()) {
            gtk_text_view_get_iter_location(view, &first, &glyph);
            const auto source = boundaries[offset];
            GtkTextIter caret;
            GdkRectangle cursor;
            gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
            gtk_text_view_get_cursor_locations(view, &caret, &cursor, nullptr);
            const bool caret_visible = !parked && cursor.x >= visible.x && cursor.x < visible.x + visible.width
                && cursor.y >= visible.y && cursor.y < visible.y + visible.height;
            reading = std::pair{source, Viewport{visible.y - glyph.y,
                gtk_adjustment_get_value(native_horizontal) - glyph.x, true, source, caret_visible}};
        }
    }
    return {retain_source(), selection(), row, reading};
}

bool Editor::restore(const Checkpoint &point) {
    if (hick_editor_restore(source.get(), snapshot.get(), point.source.get()) != HICK_EDITOR_OK)
        return false;
    snapshot.reset(hick_editor_snapshot(source.get()));
    rich_changed();
    const auto style=NativeRowsStyle::capture(view);
    if(style && !code_wrap && !prose_wrap && gtk_text_view_get_wrap_mode(view)!=GTK_WRAP_NONE
        && native_rows && native_rows_source && native_rows_style && native_rows->context_complete && native_rows->scalar_rows_complete
        && hick_editor_snapshot_matches(native_rows_source.get(),point.source.get()) && native_rows_style->same(*style)) {
        cancel_native_rows("trusted-history-restore");
        native_rows_source=retain_source();native_rows_used=false;native_rows_dirty=true;
        g_object_set_data(G_OBJECT(view),"hickory-test-native-rows",GSIZE_TO_POINTER(native_rows->starts.size()+1));
        g_object_set_data(G_OBJECT(view),"hickory-test-native-complete",GINT_TO_POINTER(2));
        g_object_set_data_full(G_OBJECT(view),"hickory-test-native-hash",g_strdup(native_rows->audit_hash.c_str()),g_free);
        g_object_set_data(G_OBJECT(view),"hickory-test-native-result",GINT_TO_POINTER(2));
        g_object_set_data(G_OBJECT(view),"hickory-test-native-restore-reuses",GUINT_TO_POINTER(GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(view),"hickory-test-native-restore-reuses"))+1));
        if(g_getenv("HICKORY_EDITOR_TRACE_LAYOUT"))g_printerr("NATIVE_RESTORE_REUSE rows=%zu\n",native_rows->starts.size());
    }
    return show_checkpoint(point);
}

bool Editor::show_checkpoint(const Checkpoint &point) {
    if (point.whole_selection_row)
        return show(*point.whole_selection_row, std::nullopt, std::nullopt, true);
    size_t line;
    if (point.reading && hick_editor_line_at(snapshot.get(), point.reading->first, &line) == HICK_EDITOR_OK) {
        const bool shown = show(line, point.reading->first, std::nullopt, false,
                    point.reading->second, point.selection);
        if (shown && native_rows_pending && !code_wrap && !prose_wrap && gtk_text_view_get_wrap_mode(view)!=GTK_WRAP_NONE) {
            if(auto style=NativeRowsStyle::capture(view))native_checkpoint_reading=NativeCheckpointReading{retain_source(),std::move(style),selection_version,point.selection,*point.reading};
        }
        return shown;
    }
    const auto [anchor, caret] = point.selection;
    return hick_editor_line_at(snapshot.get(), caret, &line) == HICK_EDITOR_OK &&
           show(line, caret, anchor);
}

void Editor::update_history_actions() {
    const bool editable = !preediting && gtk_text_view_get_editable(view);
    const bool undo = is_collaborative() ? can_replay_replica(true) : history_cursor > 0;
    const bool redo = is_collaborative() ? can_replay_replica(false) : history_cursor < history.size();
    gtk_widget_action_set_enabled(GTK_WIDGET(view), "text.undo", editable && undo);
    gtk_widget_action_set_enabled(GTK_WIDGET(view), "text.redo", editable && redo);
    update_find_actions();
}

bool Editor::finish_plain_action(const Checkpoint &before, bool failed) {
    const auto staged = std::exchange(plain_draft, std::nullopt);
    if (!staged) return true;
    bool committed = false;
    if (!failed && gtk_text_view_get_editable(view)) {
        if (staged->new_end - staged->first <= window_units) {
            const auto replacement = read(snapshot.get(), staged->first, staged->new_end);
            if (replacement)
                committed = replace_source(before.source.get(), staged->first, staged->old_end, *replacement);
        } else {
            // An unusually wide action still publishes atomically by sharing
            // rope nodes; it does not copy an unbounded envelope on the UI path.
            committed = hick_editor_restore(source.get(), before.source.get(), snapshot.get()) == HICK_EDITOR_OK;
            if (committed) snapshot = retain_source();
        }
    }
    if (!committed) {
        snapshot = retain_source();
        if (!show_checkpoint(before)) show(0);
    }
    rich_changed();
    update_history_actions();
    return committed;
}

void Editor::finish_action() {
    auto before = std::exchange(pending, std::nullopt);
    schedule_primary();
    const auto failed = std::exchange(refused, false);
    if (before && (code_wrap || prose_wrap)) {
        wrap_dirty = true;
        schedule_scroll();
    }
    if (before && is_collaborative()) {
        finish_replica_action(*before, failed);
        return;
    }
    if (before && plain_draft && !finish_plain_action(*before, failed)) return;
    if (!before || hick_editor_snapshot_matches(before->source.get(), snapshot.get()))
        return;
    if (failed) {
        restore(*before);
        return;
    }
    history.erase(history.begin() + history_cursor, history.end());
    auto after = checkpoint();
    const bool visible_edit = before->reading && before->reading->second.reveal_caret;
    if (after.reading) after.reading->second.reveal_caret = visible_edit;
    history.push_back({std::move(*before), std::move(after)});
    if (history.size() > 128)
        history.pop_front();
    history_cursor = history.size();
    update_history_actions();
    schedule_primary();
}

void Editor::replay(bool backward) {
    if (installing || grouping || pending || preediting || !gtk_text_view_get_editable(view))
        return;
    if (is_collaborative()) {
        replay_replica(backward);
        return;
    }
    if (backward && history_cursor > 0 && restore(history[history_cursor - 1].before))
        --history_cursor;
    if (!backward && history_cursor < history.size() && restore(history[history_cursor].after))
        ++history_cursor;
    update_history_actions();
}

struct HistoryTextView {
    GtkTextView parent;
};

using HistoryTextViewClass = GtkTextViewClass;
#if GTK_CHECK_VERSION(4, 22, 0)
void source_accessible_text_init(GtkAccessibleTextInterface *api);
G_DEFINE_TYPE_WITH_CODE(HistoryTextView, history_text_view, GTK_TYPE_TEXT_VIEW,
    G_IMPLEMENT_INTERFACE(GTK_TYPE_ACCESSIBLE_TEXT, source_accessible_text_init))
#else
G_DEFINE_TYPE(HistoryTextView, history_text_view, GTK_TYPE_TEXT_VIEW)
#endif

void history_text_view_init(HistoryTextView *) {}

GskRenderNode *quantize_text_nodes(GskRenderNode *node, float origin, size_t &count) {
    switch (gsk_render_node_get_node_type(node)) {
    case GSK_TEXT_NODE: {
        auto offset = *gsk_text_node_get_offset(node);
        const float global_y = float(double(offset.y) + double(origin));
        const float local_y = float(double(global_y) - double(origin));
        if (local_y == offset.y) return gsk_render_node_ref(node);
        offset.y = local_y;
        guint length = 0; const auto *data = gsk_text_node_get_glyphs(node, &length);
        auto *glyphs = pango_glyph_string_new(); pango_glyph_string_set_size(glyphs, int(length));
        std::copy(data, data+length, glyphs->glyphs);
        std::fill(glyphs->log_clusters,glyphs->log_clusters+length,0);
        auto *next = gsk_text_node_new(gsk_text_node_get_font(node),glyphs,gsk_text_node_get_color(node),&offset);
        pango_glyph_string_free(glyphs); ++count; return next;
    }
    case GSK_CONTAINER_NODE: {
        std::vector<GskRenderNode *> children;
        for (guint n=0;n<gsk_container_node_get_n_children(node);++n)
            children.push_back(quantize_text_nodes(gsk_container_node_get_child(node,n),origin,count));
        auto *next=gsk_container_node_new(children.data(),children.size());
        for(auto *child:children)gsk_render_node_unref(child);return next;
    }
    case GSK_TRANSFORM_NODE: {
        auto *child=quantize_text_nodes(gsk_transform_node_get_child(node),origin,count);
        auto *next=gsk_transform_node_new(child,gsk_transform_node_get_transform(node));gsk_render_node_unref(child);return next;
    }
    case GSK_CLIP_NODE: {
        auto *child=quantize_text_nodes(gsk_clip_node_get_child(node),origin,count);
        auto *next=gsk_clip_node_new(child,gsk_clip_node_get_clip(node));gsk_render_node_unref(child);return next;
    }
    case GSK_ROUNDED_CLIP_NODE: {
        auto *child=quantize_text_nodes(gsk_rounded_clip_node_get_child(node),origin,count);
        auto *next=gsk_rounded_clip_node_new(child,gsk_rounded_clip_node_get_clip(node));gsk_render_node_unref(child);return next;
    }
    default:return gsk_render_node_ref(node);
    }
}
void history_text_view_class_init(HistoryTextViewClass *klass) {
    GTK_WIDGET_CLASS(klass)->snapshot = +[](GtkWidget *widget,GtkSnapshot *snapshot) {
        auto *parent = GTK_WIDGET_CLASS(history_text_view_parent_class);
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget),owner_key));
        if (!editor || !editor->native_context_prefix || !editor->native_rows || !editor->native_rows_source
            || !hick_editor_snapshot_matches(editor->native_rows_source.get(),editor->published_snapshot())) { parent->snapshot(widget,snapshot); return; }
        const auto style = NativeRowsStyle::capture(editor->view);
        const auto row = std::lower_bound(editor->native_rows->starts.begin(),editor->native_rows->starts.end(),editor->boundaries.front());
        if (!style || !editor->native_rows_style->same(*style) || row==editor->native_rows->starts.end() || *row!=editor->boundaries.front()) { parent->snapshot(widget,snapshot); return; }
        const auto index = size_t(row-editor->native_rows->starts.begin());
        const float origin = float(editor->native_rows->origins.at(index)/PANGO_SCALE);
        auto *temporary = gtk_snapshot_new(); parent->snapshot(widget,temporary);
        auto *original = gtk_snapshot_free_to_node(temporary); if (!original) return;
        size_t changed = 0; auto *next = quantize_text_nodes(original,origin,changed);
        gtk_snapshot_append_node(snapshot,next);gsk_render_node_unref(next);gsk_render_node_unref(original);
        if (g_getenv("HICKORY_EDITOR_TRACE_LAYOUT")) g_printerr("TEXT_QUANTIZATION origin=%.17g changed=%zu\n",double(origin),changed);
    };
    GTK_WIDGET_CLASS(klass)->realize = +[](GtkWidget *widget) {
        GTK_WIDGET_CLASS(history_text_view_parent_class)->realize(widget);
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (!editor) return;
        editor->primary_clipboard = GDK_CLIPBOARD(g_object_ref(gtk_widget_get_primary_clipboard(widget)));
        const bool guarded = std::exchange(editor->installing, true);
        gtk_text_buffer_remove_selection_clipboard(editor->buffer, editor->primary_clipboard);
        editor->installing = guarded;
        g_signal_connect(editor->primary_clipboard, "changed", G_CALLBACK(+[](GdkClipboard *clipboard, gpointer data) {
            auto &editor = *static_cast<Editor *>(data);
            if (editor.primary_changing || !editor.primary_content
                || gdk_clipboard_get_content(clipboard) == editor.primary_content) return;
            g_clear_object(&editor.primary_content);
            if (editor.primary_idle) g_source_remove(std::exchange(editor.primary_idle, 0));
            const auto caret = editor.selection().caret;
            const bool guarded = std::exchange(editor.installing, true);
            GtkTextIter at;
            gtk_text_buffer_get_iter_at_mark(editor.buffer, &at, gtk_text_buffer_get_insert(editor.buffer));
            gtk_text_buffer_place_cursor(editor.buffer, &at);
            editor.whole_selection = false;
            editor.parked = Selection();
            editor.parked->anchor = editor.parked->caret = caret;
            editor.installing = guarded;
            ++editor.selection_version;
            editor.schedule_presence();
        }), editor);
        editor->schedule_primary();
    };
    GTK_WIDGET_CLASS(klass)->unrealize = +[](GtkWidget *widget) {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor && editor->primary_clipboard) {
            auto *clipboard = GDK_CLIPBOARD(g_object_ref(editor->primary_clipboard));
            editor->release_primary();
            gtk_text_buffer_add_selection_clipboard(editor->buffer, clipboard);
            g_object_unref(clipboard);
        }
        GTK_WIDGET_CLASS(history_text_view_parent_class)->unrealize(widget);
    };
    GTK_WIDGET_CLASS(klass)->size_allocate = +[](GtkWidget *widget, int width, int height, int baseline) {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        const bool width_changed = editor && std::exchange(editor->allocated_width, width) != width;
        const bool height_changed = editor && std::exchange(editor->allocated_height, height) != height;
        const bool changed = width_changed || (height_changed && editor->native_window_reduced);
        if (changed && editor->native_window_reduced) editor->native_window_recheck = true;
        const bool restore = changed && gtk_text_view_get_wrap_mode(GTK_TEXT_VIEW(widget)) != GTK_WRAP_NONE
            && editor->remember_reading_position();
        GTK_WIDGET_CLASS(history_text_view_parent_class)->size_allocate(widget, width, height, baseline);
        if (changed && editor->horizontal_row) {
            editor->horizontal_reference.reset();
            editor->deferred_column = size_t(gtk_adjustment_get_value(editor->columns));
        }
        if (changed && editor->prose_wrap) editor->wrap_dirty = true;
        const bool native = editor && !editor->code_wrap && !editor->prose_wrap && gtk_text_view_get_wrap_mode(editor->view) != GTK_WRAP_NONE;
        if (changed && native) editor->native_rows_dirty = true;
        if (restore || (changed && (editor->prose_wrap || editor->horizontal_row || native))) editor->schedule_scroll();
    };
    GTK_WIDGET_CLASS(klass)->css_changed = +[](GtkWidget *widget, GtkCssStyleChange *change) {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        const bool native = editor && !editor->code_wrap && !editor->prose_wrap && gtk_text_view_get_wrap_mode(editor->view) != GTK_WRAP_NONE;
        if (editor && editor->native_window_reduced) editor->native_window_recheck = true;
        if (editor && (editor->prose_wrap || native)) editor->remember_reading_position();
        GTK_WIDGET_CLASS(history_text_view_parent_class)->css_changed(widget, change);
        if (editor && editor->prose_wrap) { editor->wrap_dirty = true; editor->schedule_scroll(); }
        if (native) { editor->native_rows_dirty = true; editor->schedule_scroll(); }
    };
#ifdef HICK_EDITOR_GTK_COLLABORATION
    klass->snapshot_layer = +[](GtkTextView *view, GtkTextViewLayer layer, GtkSnapshot *snapshot) {
        auto *parent = GTK_TEXT_VIEW_CLASS(history_text_view_parent_class);
        if (parent->snapshot_layer)
            parent->snapshot_layer(view, layer, snapshot);
        if (layer == GTK_TEXT_VIEW_LAYER_ABOVE_TEXT) {
            auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(view), owner_key));
            if (editor)
                editor->snapshot_peer_carets(snapshot);
        }
    };
#endif
    auto activate = +[](GtkWidget *widget, const char *name, GVariant *) {
        if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)))
            editor->replay(g_str_equal(name, "text.undo"));
    };
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "text.undo", nullptr, activate);
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "text.redo", nullptr, activate);
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "selection.select-all", nullptr,
        +[](GtkWidget *widget, const char *, GVariant *) {
            if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)))
                editor->select_all();
        });
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "search.find", nullptr,
        +[](GtkWidget *widget, const char *, GVariant *) {
            if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)))
                editor->open_find();
        });
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "rich.preview-table", nullptr,
        +[](GtkWidget *widget, const char *, GVariant *) {
            if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)))
                editor->show_table_preview();
        });
    gtk_widget_class_install_action(GTK_WIDGET_CLASS(klass), "rich.preview-equation", nullptr,
        +[](GtkWidget *widget, const char *, GVariant *) {
            if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)))
                editor->show_equation_preview();
        });
}
#if GTK_CHECK_VERSION(4, 22, 0)
std::string accessible_language(GtkTextView *view) {
    auto *language = pango_context_get_language(gtk_text_view_get_ltr_context(view));
    return language ? pango_language_to_string(language) : "";
}
std::string accessible_plain_text(std::string_view source);
struct AccessibleDisplayText {
    std::string text;
    std::vector<size_t> checkpoints{0};
    size_t length = 0;
    explicit AccessibleDisplayText(std::string value) : text(std::move(value)) {
        for (size_t byte = 0; byte < text.size();) {
            byte = size_t(g_utf8_next_char(text.data() + byte) - text.data());
            if (++length % 256 == 0) checkpoints.push_back(byte);
        }
    }
    size_t byte_at(size_t scalar) const {
        scalar = std::min(scalar, length);
        size_t byte = checkpoints.at(scalar / 256);
        for (size_t n = scalar % 256; n; --n) byte = size_t(g_utf8_next_char(text.data() + byte) - text.data());
        return byte;
    }
};
GBytes *accessible_display_bytes(const std::shared_ptr<const AccessibleDisplayText> &display, size_t first, size_t last) {
    first = std::min(first, display->length); last = std::min(last, display->length);
    if (first > last) return g_bytes_new(nullptr, 0);
    const auto a = display->byte_at(first), b = display->byte_at(last);
    auto *owner = new std::shared_ptr<const AccessibleDisplayText>(display);
    return g_bytes_new_with_free_func(display->text.data() + a, b - a,
        +[](gpointer value) { delete static_cast<std::shared_ptr<const AccessibleDisplayText> *>(value); }, owner);
}
struct AccessibleSemanticIndex {
    struct Payload {
        std::shared_ptr<const AccessibleDisplayText> display;
        std::vector<uint32_t> words, sentences;
        std::vector<uint64_t> cursor_bits;
        std::vector<uint32_t> cursor_blocks, cursor_sparse;
        std::vector<std::pair<uint32_t, uint32_t>> parts;
        explicit Payload(std::string text) : display(std::make_shared<AccessibleDisplayText>(std::move(text))),
            cursor_bits((display->length + 64) / 64, 0) {}
        void add_cursor(size_t point) {
            const auto index = point / 64;
            auto &block = cursor_bits.at(index);
            if (!block) cursor_blocks.push_back(uint32_t(index));
            block |= uint64_t{1} << (point % 64);
        }
        void compact_cursors() {
            size_t count = 0;
            for (auto index : cursor_blocks) count += std::popcount(cursor_bits[index]);
            const auto bitmap_bytes = cursor_bits.capacity() * sizeof(uint64_t) + cursor_blocks.capacity() * sizeof(uint32_t);
            if (count * sizeof(uint32_t) >= bitmap_bytes) return;
            cursor_sparse.reserve(count);
            for (auto index : cursor_blocks) {
                auto bits = cursor_bits[index];
                while (bits) {
                    cursor_sparse.push_back(uint32_t(size_t(index) * 64 + std::countr_zero(bits)));
                    bits &= bits - 1;
                }
            }
            std::vector<uint64_t>().swap(cursor_bits);
            std::vector<uint32_t>().swap(cursor_blocks);
        }
        size_t cursor_after(size_t point) const {
            if (cursor_bits.empty()) {
                const auto next = std::upper_bound(cursor_sparse.begin(), cursor_sparse.end(), point);
                return next == cursor_sparse.end() ? display->length : *next;
            }
            const auto next = point + 1, index = next / 64;
            if (index >= cursor_bits.size()) return display->length;
            const auto rest = cursor_bits[index] & (~uint64_t{0} << (next % 64));
            if (rest) return index * 64 + std::countr_zero(rest);
            const auto block = std::upper_bound(cursor_blocks.begin(), cursor_blocks.end(), index);
            return block == cursor_blocks.end() ? display->length
                : size_t(*block) * 64 + std::countr_zero(cursor_bits[*block]);
        }
    };
    struct Paragraph {
        HickEditorRange source;
        size_t base;
        std::shared_ptr<const Payload> data;
        size_t byte_first = 0, byte_last = 0, scalar_length = 0;
    };
    std::string language;
    std::shared_ptr<const AccessibleDisplayText> display;
    DocumentCoordinates coordinates{nullptr, hick_editor_projection_close};
    std::vector<Paragraph> paragraphs;
    size_t source_read_bytes = 0, reused = 0, rebuilt = 0;
    bool logical_ready = false;
};
bool accessible_paragraph_slot(AccessibleSemanticIndex &index, HickEditorRange line, size_t base,
    std::shared_ptr<const AccessibleSemanticIndex::Payload> data = {}) {
    size_t end;
    if (hick_editor_projection_from_utf16(index.coordinates.get(), line.end, &end) != HICK_EDITOR_OK
        || end < base || end > index.display->length) return false;
    const auto first = index.display->byte_at(base); auto last = index.display->byte_at(end);
    const bool terminated = last > first && index.display->text[last - 1] == '\n';
    if (terminated) --last;
    const auto length = end - base - size_t(terminated);
    if (data && data->display->length != length) return false;
    index.paragraphs.push_back({line, base, std::move(data), first, last, length});
    return true;
}
bool logical_cancelled(const std::atomic_bool &cancel) { return cancel.load(std::memory_order_relaxed); }
std::shared_ptr<const AccessibleSemanticIndex::Payload> accessible_paragraph_data(std::string_view text,
    const std::string &language, const std::atomic_bool &cancel) {
    if (logical_cancelled(cancel)) return {};
    const auto length = size_t(g_utf8_strlen(text.data(), text.size()));
    if (text.size() > G_MAXINT || length >= G_MAXINT || logical_cancelled(cancel)) return {};
    auto data = std::make_shared<AccessibleSemanticIndex::Payload>(std::string(text));
    size_t begin = 0, base = 0;
    for (;;) {
        if (logical_cancelled(cancel)) return {};
        const auto separator = text.find("\xe2\x80\xa9", begin);
        const auto end = separator == std::string_view::npos ? text.size() : separator;
        const auto part = text.substr(begin, end - begin);
        const auto count = size_t(g_utf8_strlen(part.data(), part.size()));
        data->parts.emplace_back(uint32_t(base), uint32_t(base + count));
        std::vector<PangoLogAttr> attrs(count + 1);
        const bool trace_pango = count > window_units && g_getenv("HICKORY_A11Y_TRACE_DELTA");
        if (trace_pango) g_printerr("A11Y_LOGICAL token=%p stage=pango-begin time_us=%" G_GINT64_FORMAT "\n",
            static_cast<const void *>(&cancel), g_get_monotonic_time());
        pango_get_log_attrs(part.data(), int(part.size()), -1,
            language.empty() ? nullptr : pango_language_from_string(language.c_str()), attrs.data(), int(attrs.size()));
        if (trace_pango) g_printerr("A11Y_LOGICAL token=%p stage=pango-end time_us=%" G_GINT64_FORMAT "\n",
            static_cast<const void *>(&cancel), g_get_monotonic_time());
        if (logical_cancelled(cancel)) return {};
        for (size_t at = 0; at <= count; ++at) {
            if (!(at % 1024) && logical_cancelled(cancel)) return {};
            if (attrs[at].is_cursor_position) data->add_cursor(base + at);
            if (attrs[at].is_word_start) data->words.push_back(uint32_t(base + at));
            if (attrs[at].is_sentence_start) data->sentences.push_back(uint32_t(base + at));
        }
        if (separator == std::string_view::npos) break;
        begin = end + 3; base += count + 1;
    }
    if (logical_cancelled(cancel)) return {};
    data->compact_cursors();
    return logical_cancelled(cancel) ? nullptr : data;
}
std::shared_ptr<const AccessibleSemanticIndex> prepare_accessible_semantics(
    const HickEditorSnapshot *source, const std::string &display, const std::string &language, size_t source_read_bytes = 0) {
    auto result = std::make_shared<AccessibleSemanticIndex>(); result->language = language;
    result->source_read_bytes = source_read_bytes;
    result->display = std::make_shared<AccessibleDisplayText>(display);
    result->coordinates = DocumentCoordinates(hick_editor_projection_open(source), hick_editor_projection_close);
    if (!result->coordinates) return result;
    size_t begin = 0, base = 0;
    while (begin < display.size()) {
        const auto found = display.find('\n', begin);
        const auto end = found == std::string::npos ? display.size() : found;
        const bool terminated = found != std::string::npos;
        const std::string_view text(display.data() + begin, end - begin);
        const auto length = size_t(g_utf8_strlen(text.data(), text.size()));
        if (text.size() > window_units) {
            size_t first, last, row; HickEditorRange line;
            if (hick_editor_projection_to_utf16(result->coordinates.get(), base, &first) == HICK_EDITOR_OK
                && hick_editor_projection_to_utf16(result->coordinates.get(), base + length + size_t(terminated), &last) == HICK_EDITOR_OK
                && hick_editor_line_at(source, first, &row) == HICK_EDITOR_OK
                && hick_editor_line_utf16(source, row, &line) == HICK_EDITOR_OK
                && line.start == first && line.end == last && last - first > window_units) {
                result->paragraphs.push_back({line, base, {}, begin, end, length}); ++result->rebuilt;
            }
        }
        base += length + size_t(terminated); begin = end + size_t(terminated);
    }
    result->logical_ready = result->paragraphs.empty();
    return result;
}

bool accessible_paragraph_range(const HickEditorSnapshot *source, HickEditorRange line, size_t &materialized_bytes) {
    size_t row; HickEditorRange actual;
    if (hick_editor_line_at(source, line.start, &row) != HICK_EDITOR_OK
        || hick_editor_line_utf16(source, row, &actual) != HICK_EDITOR_OK
        || actual.start != line.start || actual.end != line.end) return false;
    const auto boundary = [&](size_t point) {
        const auto text = read(source, point - 1, point);
        if (text) materialized_bytes += text->size();
        return text == "\n";
    };
    return (!line.start || boundary(line.start))
        && (line.end == hick_editor_utf16_length(source) || boundary(line.end));
}
std::shared_ptr<const AccessibleSemanticIndex> update_accessible_semantics(
    const AccessibleSemanticIndex &previous, const HickEditorSnapshot *source, DocumentCoordinates coordinates,
    HickEditorRange removed, HickEditorRange inserted, size_t base, const std::string &before, const std::string &after) {
    if (!previous.display || base > previous.display->length) return {};
    const auto old_length = size_t(g_utf8_strlen(before.data(), before.size()));
    if (old_length > previous.display->length - base) return {};
    const auto display_first = previous.display->byte_at(base), display_last = previous.display->byte_at(base + old_length);
    if (std::string_view(previous.display->text).substr(display_first, display_last - display_first) != before) return {};
    std::string text;
    text.reserve(previous.display->text.size() - (display_last - display_first) + after.size());
    text.append(previous.display->text, 0, display_first); text += after;
    text.append(previous.display->text, display_last, std::string::npos);
    auto result = std::make_shared<AccessibleSemanticIndex>(); result->language = previous.language;
    result->display = std::make_shared<AccessibleDisplayText>(std::move(text));
    result->coordinates = std::move(coordinates);
    if (result->display->length != hick_editor_projection_length(result->coordinates.get())) return {};
    for (const auto &paragraph : previous.paragraphs) {
        auto line = paragraph.source;
        if (line.end <= removed.start) {}
        else if (line.start >= removed.end) {
            line.start = inserted.end + (line.start - removed.end);
            line.end = inserted.end + (line.end - removed.end);
        } else continue;
        size_t base;
        if (accessible_paragraph_range(source, line, result->source_read_bytes)
            && hick_editor_projection_from_utf16(result->coordinates.get(), line.start, &base) == HICK_EDITOR_OK) {
            if (!accessible_paragraph_slot(*result, line, base, paragraph.data)) return {};
            if (paragraph.data) ++result->reused; else ++result->rebuilt;
        }
    }
    size_t first, last;
    if (hick_editor_line_at(source, inserted.start, &first) != HICK_EDITOR_OK
        || hick_editor_line_at(source, inserted.end, &last) != HICK_EDITOR_OK) return {};
    for (size_t row = first; row <= last; ++row) {
        HickEditorRange line; size_t base;
        if (hick_editor_line_utf16(source, row, &line) != HICK_EDITOR_OK) return {};
        if (line.end - line.start <= window_units || !accessible_paragraph_range(source, line, result->source_read_bytes)) continue;
        if (std::any_of(result->paragraphs.begin(), result->paragraphs.end(), [&](const auto &p) {
            return p.source.start == line.start && p.source.end == line.end; })) continue;
        if (hick_editor_projection_from_utf16(result->coordinates.get(), line.start, &base) != HICK_EDITOR_OK
            || !accessible_paragraph_slot(*result, line, base)) return {};
        ++result->rebuilt;
    }
    std::sort(result->paragraphs.begin(), result->paragraphs.end(), [](const auto &a, const auto &b) { return a.source.start < b.source.start; });
    result->logical_ready = std::all_of(result->paragraphs.begin(), result->paragraphs.end(), [](const auto &p) { return bool(p.data); });
    return result;
}
#if GTK_CHECK_VERSION(4, 22, 0)
struct AccessibleLogicalRequest {
    Snapshot source;
    std::shared_ptr<const AccessibleSemanticIndex> index;
    GWeakRef view;
    std::shared_ptr<std::atomic_bool> cancel;
    AccessibleLogicalRequest(Snapshot source, std::shared_ptr<const AccessibleSemanticIndex> index, GtkTextView *widget,
        std::shared_ptr<std::atomic_bool> cancel)
        : source(std::move(source)), index(std::move(index)), cancel(std::move(cancel)) {
        g_weak_ref_init(&view, G_OBJECT(widget));
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_LOGICAL job=%p stage=queued time_us=%" G_GINT64_FORMAT " token=%p\n",
                static_cast<const void *>(this), g_get_monotonic_time(), static_cast<const void *>(this->cancel.get()));
    }
    ~AccessibleLogicalRequest() {
        g_weak_ref_clear(&view); index.reset(); source.reset();
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_LOGICAL job=%p stage=release time_us=%" G_GINT64_FORMAT "\n", static_cast<const void *>(this), g_get_monotonic_time());
    }
};
void Editor::cancel_accessible_logical(const char *reason) {
    if (accessible_logical_cancel && !accessible_logical_cancel->exchange(true, std::memory_order_relaxed)
        && g_getenv("HICKORY_A11Y_TRACE_DELTA"))
        g_printerr("A11Y_LOGICAL cancel_requested token=%p time_us=%" G_GINT64_FORMAT " reason=%s\n",
            static_cast<const void *>(accessible_logical_cancel.get()), g_get_monotonic_time(), reason);
}
void Editor::prepare_accessible_logical() {
    if (!accessible_semantics || accessible_semantics->logical_ready || accessible_logical_pending
        || !hick_editor_projection_matches(accessible_semantics->coordinates.get(), published_snapshot())) return;
    accessible_logical_pending = true;
    accessible_logical_cancel = std::make_shared<std::atomic_bool>(false);
    accessible_logical_index = accessible_semantics;
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *answer, gpointer) {
        auto &request = *static_cast<AccessibleLogicalRequest *>(g_task_get_task_data(G_TASK(answer)));
        std::unique_ptr<AccessibleSemanticIndex> result(static_cast<AccessibleSemanticIndex *>(g_task_propagate_pointer(G_TASK(answer), nullptr)));
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget) {
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
                g_printerr("A11Y_LOGICAL job=%p stage=discard time_us=%" G_GINT64_FORMAT " reason=widget-gone\n",
                    static_cast<const void *>(&request), g_get_monotonic_time());
            return;
        }
        if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key))) {
            const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep(GTK_WIDGET(g_object_ref(editor->root)), g_object_unref);
            const bool current_source = hick_editor_snapshot_matches(request.source.get(), editor->published_snapshot());
            const bool current_index = editor->accessible_semantics == request.index;
            const bool current_language = request.index->language == accessible_language(editor->view);
            const bool cancelled = logical_cancelled(*request.cancel);
            const bool admit = result && !cancelled && current_source && current_index && current_language
                && !editor->installing && !editor->grouping && !editor->pending && !editor->preediting && !editor->ime_checkpoint;
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
                g_printerr("A11Y_LOGICAL job=%p stage=deliver time_us=%" G_GINT64_FORMAT " source=%d admitted=%d index=%d language=%d cancelled=%d\n",
                    static_cast<const void *>(&request), g_get_monotonic_time(), current_source, admit, current_index, current_language, cancelled);
            if (admit) editor->accessible_semantics = std::shared_ptr<const AccessibleSemanticIndex>(std::move(result));
            editor->accessible_logical_pending = false;
            editor->accessible_logical_cancel.reset(); editor->accessible_logical_index.reset();
            editor->accessibility_changed();
        } else if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_LOGICAL job=%p stage=discard time_us=%" G_GINT64_FORMAT " reason=owner-gone\n",
                static_cast<const void *>(&request), g_get_monotonic_time());
        g_object_unref(widget);
    }, nullptr);
    Snapshot source(hick_editor_preview_replace(published_snapshot(), 0, 0, nullptr, 0), hick_editor_release);
    g_task_set_task_data(task, new AccessibleLogicalRequest(std::move(source), accessible_semantics, view, accessible_logical_cancel),
        +[](gpointer value) { delete static_cast<AccessibleLogicalRequest *>(value); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer value, GCancellable *) {
        const auto &request = *static_cast<AccessibleLogicalRequest *>(value);
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_LOGICAL job=%p stage=begin time_us=%" G_GINT64_FORMAT "\n",
                static_cast<const void *>(&request), g_get_monotonic_time());
        auto result = std::make_unique<AccessibleSemanticIndex>();
        result->language = request.index->language; result->display = request.index->display;
        result->coordinates = DocumentCoordinates(hick_editor_projection_open(request.source.get()), hick_editor_projection_close);
        result->paragraphs = request.index->paragraphs; result->source_read_bytes = request.index->source_read_bytes;
        result->reused = request.index->reused;
        for (auto &paragraph : result->paragraphs) {
            if (logical_cancelled(*request.cancel)) break;
            if (paragraph.data) continue;
            const auto &text = result->display->text;
            if (paragraph.byte_first <= paragraph.byte_last && paragraph.byte_last <= text.size()) {
                paragraph.data = accessible_paragraph_data(std::string_view(text).substr(paragraph.byte_first,
                    paragraph.byte_last - paragraph.byte_first), result->language, *request.cancel);
                if (paragraph.data) ++result->rebuilt;
            }
        }
        const bool cancelled = logical_cancelled(*request.cancel);
        if (cancelled) result.reset(); else result->logical_ready = true;
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) {
            size_t byte_index_bytes = 0;
            if (result) for (const auto &paragraph : result->paragraphs)
                if (paragraph.data) byte_index_bytes += paragraph.data->display->checkpoints.capacity() * sizeof(size_t);
            size_t cursor_index_bytes = 0, cursor_sparse_bytes = 0;
            if (result) for (const auto &paragraph : result->paragraphs) {
                if (!paragraph.data) continue;
                const auto sparse = paragraph.data->cursor_sparse.capacity() * sizeof(uint32_t);
                cursor_sparse_bytes += sparse;
                cursor_index_bytes += paragraph.data->cursor_bits.capacity() * sizeof(uint64_t)
                    + paragraph.data->cursor_blocks.capacity() * sizeof(uint32_t) + sparse;
            }
            g_printerr("A11Y_LOGICAL job=%p stage=end time_us=%" G_GINT64_FORMAT " rebuilt=%zu byte_index_bytes=%zu cursor_index_bytes=%zu cursor_sparse_bytes=%zu cancelled=%d\n",
                static_cast<const void *>(&request), g_get_monotonic_time(), result ? result->rebuilt : 0, byte_index_bytes, cursor_index_bytes, cursor_sparse_bytes, cancelled);
        }
        g_task_return_pointer(task, result.release(), +[](gpointer value) { delete static_cast<AccessibleSemanticIndex *>(value); });
    });
    g_object_unref(task);
}
#endif
#if GTK_CHECK_VERSION(4, 22, 0)
using AccessibleRowsStyle = NativeRowsStyle;
std::vector<std::pair<unsigned,unsigned>> shape_accessible_rows(std::string_view text, size_t length, const AccessibleRowsStyle &style, const std::atomic_bool &cancel) {
    if (cancel.load(std::memory_order_relaxed)) return {};
    if (text.size() > G_MAXINT || length >= G_MAXINT) return {};
    const bool separators = text.find("\xe2\x80\xa8") != std::string_view::npos
        || text.find("\xe2\x80\xa9") != std::string_view::npos;
    if (style.wrap == GTK_WRAP_NONE && !separators && text.find("\xc2\x85") == std::string_view::npos
        && std::none_of(text.begin(), text.end(), [](unsigned char byte) { return byte < 0x20 && byte != '\t'; }))
        return {{0, unsigned(length)}};
    if (style.indent > G_MAXINT / PANGO_SCALE || style.indent < G_MININT / PANGO_SCALE) return {};
    const std::unique_ptr<PangoFontMap, decltype(&g_object_unref)> map(pango_cairo_font_map_new_for_font_type(style.type), g_object_unref);
    if (!map) return {};
    pango_cairo_font_map_set_resolution(PANGO_CAIRO_FONT_MAP(map.get()), style.dpi);
    const std::unique_ptr<PangoContext, decltype(&g_object_unref)> context(pango_font_map_create_context(map.get()), g_object_unref);
    pango_context_set_font_description(context.get(), style.font.get());
    pango_context_set_language(context.get(), pango_language_from_string(style.language.c_str()));
    pango_context_set_base_dir(context.get(), style.direction); pango_context_set_base_gravity(context.get(), style.gravity);
    pango_context_set_gravity_hint(context.get(), style.hint); pango_context_set_round_glyph_positions(context.get(), style.round);
    if (style.matrix) pango_context_set_matrix(context.get(), &*style.matrix);
    pango_cairo_context_set_font_options(context.get(), style.options.get());
    std::vector<std::pair<unsigned,unsigned>> rows;
    size_t byte = 0; unsigned scalar = 0;
    const auto advance = [&](size_t target) {
        while (byte < target) { byte = size_t(g_utf8_next_char(text.data() + byte) - text.data()); ++scalar; }
        return scalar;
    };
    if (!visit_native_paragraph_rows(text,context.get(),style.width,style.indent,style.wrap,style.tabs.get(),
        [&](size_t base, const PangoLayoutLine *line) {
            if (cancel.load(std::memory_order_relaxed)) return false;
            const auto first=advance(base+size_t(line->start_index));
            const auto last=advance(base+size_t(line->start_index)+size_t(line->length));
            rows.emplace_back(first,last);
            // Opt-in lifecycle witness: pause after real partial output exists.
            if (rows.size()==64) if (const auto *barrier=g_getenv("HICKORY_A11Y_ROWS_CANCEL_BARRIER")) {
                if (!g_file_test(barrier,G_FILE_TEST_EXISTS)) {
                    if (!g_file_set_contents(barrier,"64",2,nullptr)) return false;
                    const auto deadline=g_get_monotonic_time()+5*G_TIME_SPAN_SECOND;
                    while (!cancel.load(std::memory_order_relaxed) && g_get_monotonic_time()<deadline) g_usleep(1000);
                    if (cancel.load(std::memory_order_relaxed)) {
                        const auto marker=std::string(barrier)+".cancelled";
                        g_file_set_contents(marker.c_str(),"64",2,nullptr);
                        return false;
                    }
                    return false;
                }
            }
            return true;
        },[&] {return cancel.load(std::memory_order_relaxed);})) return {};
    return rows;
}

struct AccessibleRowIndex {
    Snapshot source{nullptr, hick_editor_release};
    std::shared_ptr<const AccessibleRowsStyle> style;
    HickEditorRange line;
    std::vector<std::pair<unsigned, unsigned>> rows;
};
struct AccessibleRowsRequest {
    GWeakRef view;
    std::shared_ptr<AccessibleRowIndex> result;
    std::shared_ptr<const AccessibleDisplayText> display;
    size_t first, last, length;
    std::shared_ptr<std::atomic_bool> cancel;
    AccessibleRowsRequest(GtkTextView *widget, std::shared_ptr<AccessibleRowIndex> result,
        std::shared_ptr<const AccessibleDisplayText> display, size_t first, size_t last, size_t length, std::shared_ptr<std::atomic_bool> cancel)
        : result(std::move(result)), display(std::move(display)), first(first), last(last), length(length), cancel(std::move(cancel)) { g_weak_ref_init(&view, G_OBJECT(widget)); }
    ~AccessibleRowsRequest() {
        g_weak_ref_clear(&view); result.reset(); display.reset();
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("A11Y_ROWS request-released\n");
    }
};
void Editor::cancel_accessible_rows(const char *reason) {
    if (accessible_rows_cancel && !accessible_rows_cancel->exchange(true, std::memory_order_relaxed)
        && g_getenv("HICKORY_A11Y_TRACE_DELTA"))
        g_printerr("A11Y_ROWS cancel_requested token=%p reason=%s\n",
            static_cast<const void *>(accessible_rows_cancel.get()), reason);
}
void Editor::cancel_obsolete_accessible_rows() {
    if (!accessible_rows_inflight) return;
    const auto current = AccessibleRowsStyle::capture(view);
    if (!current || !accessible_rows_inflight->style->same(*current)
        || !hick_editor_snapshot_matches(accessible_rows_inflight->source.get(), published_snapshot())
        || installing || grouping || pending || preediting || ime_checkpoint)
        cancel_accessible_rows("source-style-or-provisional");
}
std::optional<std::pair<unsigned, unsigned>> accessible_visual_range(Editor &editor,
    const std::shared_ptr<const AccessibleSemanticIndex> &index, const AccessibleSemanticIndex::Paragraph &paragraph, unsigned local) {
    editor.cancel_obsolete_accessible_rows();
    if (editor.installing || editor.grouping || editor.pending || editor.preediting || editor.ime_checkpoint) {
        gtk_accessible_update_state(GTK_ACCESSIBLE(editor.view), GTK_ACCESSIBLE_STATE_BUSY, TRUE, -1);
        return {};
    }
    const auto style = AccessibleRowsStyle::capture(editor.view);
    if (!style) return {};
    Snapshot source(hick_editor_preview_replace(editor.published_snapshot(), 0, 0, nullptr, 0), hick_editor_release);
    if (!hick_editor_projection_matches(index->coordinates.get(), source.get())) return {};
    const auto &cached = editor.accessible_rows;
    if (cached && cached->line.start == paragraph.source.start && cached->line.end == paragraph.source.end
        && hick_editor_snapshot_matches(cached->source.get(), source.get()) && cached->style->same(*style)) {
        auto at = std::upper_bound(cached->rows.begin(), cached->rows.end(), local,
            [](unsigned point, const auto &row) { return point < row.first; });
        editor.accessible_native_rows_waiting=false;
        if (at == cached->rows.begin()) return {};
        gtk_accessible_update_state(GTK_ACCESSIBLE(editor.view),GTK_ACCESSIBLE_STATE_BUSY,
            editor.accessible_rows_pending || !index->logical_ready,-1);
        return *std::prev(at);
    }
    // The explicit barrier exercises the standalone LINE worker itself.
    if (!g_getenv("HICKORY_A11Y_ROWS_CANCEL_BARRIER")) {
        const auto &native=editor.native_rows;
        if (native && native->scalar_rows_complete && !native->scalar_rows.empty()
            && native->scalar_length==paragraph.scalar_length
            && editor.native_rows_line.start==paragraph.source.start && editor.native_rows_line.end==paragraph.source.end
            && editor.native_rows_style->same(*style)
            && hick_editor_snapshot_matches(editor.native_rows_source.get(),source.get())) {
            auto at=std::upper_bound(native->scalar_rows.begin(),native->scalar_rows.end(),local,
                [](unsigned point,const auto &row) { return point<row.first; });
            editor.accessible_native_rows_waiting=false;
            gtk_accessible_update_state(GTK_ACCESSIBLE(editor.view),GTK_ACCESSIBLE_STATE_BUSY,
                editor.accessible_rows_pending || !index->logical_ready,-1);
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA") && GPOINTER_TO_INT(g_object_get_data(G_OBJECT(editor.view),"hickory-test-native-a11y-wait"))!=3)
                g_printerr("A11Y_SHARED_ROWS stage=ready rows=%zu\n",native->scalar_rows.size());
            g_object_set_data(G_OBJECT(editor.view),"hickory-test-native-a11y-wait",GINT_TO_POINTER(3));
            return at==native->scalar_rows.begin() ? std::optional<std::pair<unsigned,unsigned>>{} : *std::prev(at);
        }
        if (editor.native_rows_pending && !editor.native_rows_requested_terminated
            && editor.native_rows_requested_line.start==paragraph.source.start && editor.native_rows_requested_line.end==paragraph.source.end
            && editor.native_rows_requested_style->same(*style)
            && !editor.native_rows_cancel->load(std::memory_order_relaxed)
            && hick_editor_snapshot_matches(editor.native_rows_requested_source.get(),source.get())) {
            if (!editor.accessible_native_rows_waiting && g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("A11Y_SHARED_ROWS stage=wait\n");
            editor.accessible_native_rows_waiting=true;
            g_object_set_data(G_OBJECT(editor.view),"hickory-test-native-a11y-wait",GINT_TO_POINTER(2));
            gtk_accessible_update_state(GTK_ACCESSIBLE(editor.view),GTK_ACCESSIBLE_STATE_BUSY,TRUE,-1);
            return {};
        }
    }
    editor.accessible_native_rows_waiting=false;
    if (editor.accessible_rows_pending) return {};
    editor.accessible_rows_pending = true;
    gtk_accessible_update_state(GTK_ACCESSIBLE(editor.view), GTK_ACCESSIBLE_STATE_BUSY, TRUE, -1);
    auto result = std::make_shared<AccessibleRowIndex>();
    result->source = std::move(source); result->line = paragraph.source;
    result->style = style;
    editor.accessible_rows_inflight = result;
    editor.accessible_rows_cancel = std::make_shared<std::atomic_bool>(false);
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *answer, gpointer) {
        auto &request = *static_cast<AccessibleRowsRequest *>(g_task_get_task_data(G_TASK(answer)));
        const auto completed = g_task_propagate_boolean(G_TASK(answer), nullptr);
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget) {
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("A11Y_ROWS discard=widget-gone\n");
            return;
        }
        if (auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key))) {
            const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep(GTK_WIDGET(g_object_ref(editor->root)), g_object_unref);
            const auto current = AccessibleRowsStyle::capture(editor->view);
            if (!completed) request.result->rows.clear();
            const bool current_style = current && request.result->style->same(*current);
            const bool current_source = hick_editor_snapshot_matches(request.result->source.get(), editor->published_snapshot());
            const bool cancelled = request.cancel->load(std::memory_order_relaxed);
            const bool cache = !cancelled && current_style && current_source
                && !editor->installing && !editor->grouping && !editor->pending && !editor->preediting && !editor->ime_checkpoint;
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
                g_printerr("A11Y_ROWS delivery time_us=%" G_GINT64_FORMAT " source=%d style=%d cached=%d supported=%d\n",
                    g_get_monotonic_time(), current_source, current_style, cache, completed);
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
                g_printerr("A11Y_ROWS outcome cancelled=%d rows=%zu\n", cancelled, request.result->rows.size());
            if (cache) editor->accessible_rows = request.result;
            editor->accessible_rows_pending = false;
            editor->accessible_rows_inflight.reset(); editor->accessible_rows_cancel.reset();
            editor->accessibility_changed();
        } else if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("A11Y_ROWS discard=owner-gone\n");
        g_object_unref(widget);
    }, nullptr);
    if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("A11Y_ROWS request-queued\n");
    g_task_set_task_data(task, new AccessibleRowsRequest(editor.view, std::move(result), index->display,
        paragraph.byte_first, paragraph.byte_last, paragraph.scalar_length, editor.accessible_rows_cancel),
        +[](gpointer value) { delete static_cast<AccessibleRowsRequest *>(value); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer value, GCancellable *) {
        auto &request = *static_cast<AccessibleRowsRequest *>(value);
        const auto &text = request.display->text;
        if (request.first <= request.last && request.last <= text.size())
            request.result->rows = shape_accessible_rows(std::string_view(text).substr(request.first, request.last - request.first),
                request.length, *request.result->style, *request.cancel);
        if (request.cancel->load(std::memory_order_relaxed)) request.result->rows.clear();
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_ROWS worker-end cancelled=%d rows=%zu capacity=%zu\n",
                request.cancel->load(std::memory_order_relaxed), request.result->rows.size(), request.result->rows.capacity());
        g_task_return_boolean(task, !request.result->rows.empty());
    });
    g_object_unref(task);
    return {};
}
#endif
GBytes *Editor::accessible_semantic_contents(HickEditorRange line, size_t offset,
    GtkAccessibleTextGranularity granularity, unsigned *start, unsigned *end) {
    accessibility_changed();
    const auto index = accessible_semantics;
    if (!index || !accessible_announced_source
        || !hick_editor_snapshot_matches(accessible_announced_source.get(), published_snapshot())
        || !hick_editor_projection_matches(index->coordinates.get(), published_snapshot())) return nullptr;
    const auto &paragraphs = index->paragraphs;
    auto at = std::lower_bound(paragraphs.begin(), paragraphs.end(), line.start,
        [](const auto &paragraph, size_t source) { return paragraph.source.start < source; });
    if (at == paragraphs.end() || at->source.start != line.start || at->source.end != line.end || offset < at->base) return nullptr;
    const auto local = offset - at->base;
    if (local > at->scalar_length) return nullptr;
    if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE) {
        const auto range = accessible_visual_range(*this, index, *at, unsigned(local));
        if (!range) return nullptr;
        if (start) *start = unsigned(at->base + range->first); if (end) *end = unsigned(at->base + range->second);
        return accessible_display_bytes(index->display, at->base + range->first, at->base + range->second);
    }
    if (!at->data || index->language != accessible_language(view)) return nullptr;
    const auto &data = *at->data;
    const auto length = data.display->length;
    auto part = std::upper_bound(data.parts.begin(), data.parts.end(), local,
        [](size_t point, const auto &range) { return point < range.first; });
    if (part == data.parts.begin()) return nullptr;
    const auto [part_first, part_last] = *std::prev(part);
    size_t first = local, last = local;
    if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_PARAGRAPH) { first = part_first; last = part_last; }
    else {
        if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_CHARACTER) last = data.cursor_after(local);
        else {
            const auto &boundaries = granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD ? data.words : data.sentences;
            const auto next = std::upper_bound(boundaries.begin(), boundaries.end(), local);
            first = next == boundaries.begin() ? 0 : *std::prev(next);
            last = next == boundaries.end() ? length : *next;
        }
        first = std::clamp<size_t>(first, part_first, part_last);
        last = std::clamp<size_t>(last, part_first, part_last);
    }
    if (start) *start = unsigned(at->base + first); if (end) *end = unsigned(at->base + last);
    return accessible_display_bytes(at->data->display, first, last);
}
#endif
#if GTK_CHECK_VERSION(4, 22, 0)
struct SourceAccessibleRequest {
    Snapshot before, after;
    std::string language;
    std::shared_ptr<const AccessibleSemanticIndex> previous;
    bool force_full = g_getenv("HICKORY_A11Y_FORCE_FULL_DELTA") != nullptr;
    GWeakRef view;
    SourceAccessibleRequest(Snapshot before, Snapshot after, std::string language,
        std::shared_ptr<const AccessibleSemanticIndex> previous, GtkTextView *widget)
        : before(std::move(before)), after(std::move(after)), language(std::move(language)), previous(std::move(previous)) { g_weak_ref_init(&view, G_OBJECT(widget)); }
    ~SourceAccessibleRequest() { g_weak_ref_clear(&view); }
};
struct SourceAccessibleDelta {
    unsigned first, old_end, new_end;
    std::string removed, inserted;
    std::shared_ptr<const AccessibleSemanticIndex> semantics;
    size_t source_bytes = 0;
    bool bounded = false;
};
std::string accessible_plain_text(std::string_view source) {
    std::string display;
    display.reserve(source.size());
    for (size_t i = 0; i < source.size(); ++i) {
        if (source[i] == '\r' && i + 1 < source.size() && source[i + 1] == '\n') { display += '\n'; ++i; }
        else if (source[i] == '\r') display += "␍";
        else if (source[i] == 0) display += "␀";
        else display += source[i];
    }
    return display;
}

struct AccessibleReceiptWindow {
    HickEditorRange removed, inserted;
    size_t base, source_bytes;
    std::string before, after;
};
std::optional<AccessibleReceiptWindow> accessible_receipt_window(const SourceAccessibleRequest &request, const HickEditorProjection *next) {
    if (request.force_full || !request.before || !request.previous
        || !hick_editor_projection_matches(request.previous->coordinates.get(), request.before.get())) return {};
    const auto *old = request.before.get(), *source = request.after.get();
    HickEditorRange removed{}, inserted{};
    if (hick_editor_snapshot_change(source, old, &removed, &inserted) != HICK_EDITOR_OK
        || removed.end - removed.start > 65536 || inserted.end - inserted.start > 65536) return {};
    size_t first, old_last, new_first, new_last, start, old_end, new_end;
    if (hick_editor_byte_to_utf16(old, removed.start, &first) != HICK_EDITOR_OK
        || hick_editor_byte_to_utf16(old, removed.end, &old_last) != HICK_EDITOR_OK
        || hick_editor_byte_to_utf16(source, inserted.start, &new_first) != HICK_EDITOR_OK || first != new_first
        || hick_editor_byte_to_utf16(source, inserted.end, &new_last) != HICK_EDITOR_OK
        || hick_editor_utf16_to_scalar(old, first, &start) != HICK_EDITOR_OK
        || hick_editor_utf16_to_scalar(old, old_last, &old_end) != HICK_EDITOR_OK
        || hick_editor_utf16_to_scalar(source, new_last, &new_end) != HICK_EDITOR_OK) return {};
    auto left = start ? start - 1 : 0;
    size_t left_units, old_left, new_left;
    while (true) {
        if (hick_editor_scalar_to_utf16(old, left, &left_units) != HICK_EDITOR_OK) return {};
        if (hick_editor_projection_from_utf16(request.previous->coordinates.get(), left_units, &old_left) == HICK_EDITOR_OK
            && hick_editor_projection_from_utf16(next, left_units, &new_left) == HICK_EDITOR_OK) break;
        if (!left) return {}; --left;
    }
    if (old_left != new_left) return {};
    const auto old_count = hick_editor_scalar_length(old), new_count = hick_editor_scalar_length(source);
    auto suffix = std::min(size_t(2), old_count - old_end);
    size_t old_right, new_right, ignored;
    while (true) {
        if (suffix > new_count - new_end
            || hick_editor_scalar_to_utf16(old, old_end + suffix, &old_right) != HICK_EDITOR_OK
            || hick_editor_scalar_to_utf16(source, new_end + suffix, &new_right) != HICK_EDITOR_OK) return {};
        if (hick_editor_projection_from_utf16(request.previous->coordinates.get(), old_right, &ignored) == HICK_EDITOR_OK
            && hick_editor_projection_from_utf16(next, new_right, &ignored) == HICK_EDITOR_OK) break;
        if (old_end + suffix == old_count) return {}; ++suffix;
    }
    const auto before = read(old, left_units, old_right), after = read(source, left_units, new_right);
    if (!before || !after) return {};
    return AccessibleReceiptWindow{{first, old_last}, {new_first, new_last}, old_left, before->size() + after->size(),
        accessible_plain_text(*before), accessible_plain_text(*after)};
}
std::unique_ptr<SourceAccessibleDelta> source_accessible_delta(const SourceAccessibleRequest &request) {
    DocumentCoordinates next(hick_editor_projection_open(request.after.get()), hick_editor_projection_close);
    auto window = accessible_receipt_window(request, next.get());
    std::string before, after; size_t base = 0, source_bytes = 0;
    std::shared_ptr<const AccessibleSemanticIndex> semantics;
    if (window) {
        base = window->base; source_bytes = window->source_bytes;
        before = std::move(window->before); after = std::move(window->after);
        if (request.previous->language == request.language)
            semantics = update_accessible_semantics(*request.previous, request.after.get(), std::move(next), window->removed, window->inserted, base, before, after);
        if (!semantics) {
            const auto text = read(request.after.get(), 0, hick_editor_utf16_length(request.after.get()));
            if (!text) return {};
            semantics = prepare_accessible_semantics(request.after.get(), accessible_plain_text(*text), request.language, text->size());
        }
    } else {
        const auto old = request.before ? read(request.before.get(), 0, hick_editor_utf16_length(request.before.get())) : std::optional<std::string>{std::string{}};
        const auto text = read(request.after.get(), 0, hick_editor_utf16_length(request.after.get()));
        if (!old || !text) return {};
        source_bytes = old->size() + text->size();
        before = accessible_plain_text(*old); after = accessible_plain_text(*text);
        semantics = prepare_accessible_semantics(request.after.get(), after, request.language);
    }
    size_t prefix = 0, suffix = 0;
    while (prefix < before.size() && prefix < after.size() && before[prefix] == after[prefix]) ++prefix;
    while (prefix && prefix < before.size() && (uint8_t(before[prefix]) & 0xc0) == 0x80) --prefix;
    while (suffix < before.size() - prefix && suffix < after.size() - prefix
        && before[before.size() - suffix - 1] == after[after.size() - suffix - 1]) ++suffix;
    while (suffix && (uint8_t(before[before.size() - suffix]) & 0xc0) == 0x80) --suffix;
    const auto first = unsigned(base + g_utf8_strlen(before.data(), prefix));
    const auto removed = before.size() - prefix - suffix, inserted = after.size() - prefix - suffix;
    return std::make_unique<SourceAccessibleDelta>(SourceAccessibleDelta{first,
        first + unsigned(g_utf8_strlen(before.data() + prefix, removed)), first + unsigned(g_utf8_strlen(after.data() + prefix, inserted)),
        before.substr(prefix, removed), after.substr(prefix, inserted), std::move(semantics), source_bytes, bool(window)});
}

void Editor::accessibility_changed() {
    if (view) cancel_obsolete_accessible_rows();
    if (view && accessible_logical_index && (accessible_semantics != accessible_logical_index
        || !hick_editor_projection_matches(accessible_logical_index->coordinates.get(), published_snapshot())
        || accessible_logical_index->language != accessible_language(view)))
        cancel_accessible_logical("source-index-language");
    if (!accessible_active || !view || installing || grouping || pending || preediting || ime_checkpoint) return;
    if (accessible_announced_source && hick_editor_snapshot_matches(accessible_announced_source.get(), published_snapshot())
        && accessible_semantics && hick_editor_projection_matches(accessible_semantics->coordinates.get(), published_snapshot())
        && accessible_semantics->language == accessible_language(view)) {
        prepare_accessible_logical();
        gtk_accessible_update_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, accessible_rows_pending || accessible_native_rows_waiting || !accessible_semantics->logical_ready, -1);
        return;
    }
    gtk_accessible_update_state(GTK_ACCESSIBLE(view), GTK_ACCESSIBLE_STATE_BUSY, TRUE, -1);
    if (accessible_diff_pending) return;
    if (document_coordinates_pending || !document_coordinates
        || !hick_editor_projection_matches(document_coordinates.get(), published_snapshot())) {
        prepare_document_coordinates();
        return;
    }
    accessible_diff_pending = true;
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *result, gpointer) {
        auto *task = G_TASK(result);
        auto &request = *static_cast<SourceAccessibleRequest *>(g_task_get_task_data(task));
        const std::unique_ptr<SourceAccessibleDelta> delta(static_cast<SourceAccessibleDelta *>(g_task_propagate_pointer(task, nullptr)));
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget) return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor) {
            const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep(GTK_WIDGET(g_object_ref(editor->root)), g_object_unref);
            const bool current_source = hick_editor_snapshot_matches(request.after.get(), editor->published_snapshot());
            const bool admit = delta && current_source && request.language == accessible_language(editor->view)
                && !editor->installing && !editor->grouping && !editor->pending && !editor->ime_checkpoint;
            if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
                g_printerr("A11Y_SOURCE job=%p stage=deliver time_us=%" G_GINT64_FORMAT " source=%d admitted=%d\n",
                    static_cast<const void *>(&request), g_get_monotonic_time(), current_source, admit);
            if (admit) {
                editor->accessible_semantics = delta->semantics;
                if (g_getenv("HICKORY_A11Y_TRACE_DELTA")) g_printerr("A11Y_DELTA mode=%s payload_source_bytes=%zu semantic_source_bytes=%zu reused=%zu rebuild_pending=%zu\n",
                    delta->bounded ? "receipt" : "full", delta->source_bytes, delta->semantics->source_read_bytes,
                    delta->semantics->reused, delta->semantics->rebuilt);
                const auto publish = [&](GtkAccessibleTextContentChange kind, unsigned last, const std::string &text) {
                    if (last == delta->first) return;
                    editor->accessible_payload = AccessiblePayload{delta->first, last, text};
                    gtk_accessible_text_update_contents(GTK_ACCESSIBLE_TEXT(widget), kind, delta->first, last);
                    editor->accessible_payload.reset();
                };
                publish(GTK_ACCESSIBLE_TEXT_CONTENT_CHANGE_REMOVE, delta->old_end, delta->removed);
                publish(GTK_ACCESSIBLE_TEXT_CONTENT_CHANGE_INSERT, delta->new_end, delta->inserted);
                editor->accessible_announced_source = Snapshot(hick_editor_preview_replace(request.after.get(), 0, 0, nullptr, 0), hick_editor_release);
                gtk_accessible_update_state(GTK_ACCESSIBLE(widget), GTK_ACCESSIBLE_STATE_BUSY,
                    editor->accessible_rows_pending || editor->accessible_native_rows_waiting || !editor->accessible_semantics->logical_ready, -1);
                gtk_accessible_text_update_caret_position(GTK_ACCESSIBLE_TEXT(widget));
                gtk_accessible_text_update_selection_bound(GTK_ACCESSIBLE_TEXT(widget));
            }
            // Native notification callbacks may query this interface again.
            // Keep the in-flight guard until every payload has been published.
            editor->accessible_diff_pending = false;
            editor->accessibility_changed();
        }
        g_object_unref(widget);
    }, nullptr);
    Snapshot before(accessible_announced_source ? hick_editor_preview_replace(accessible_announced_source.get(), 0, 0, nullptr, 0) : nullptr, hick_editor_release);
    Snapshot after(hick_editor_preview_replace(published_snapshot(), 0, 0, nullptr, 0), hick_editor_release);
    g_task_set_task_data(task, new SourceAccessibleRequest(std::move(before), std::move(after), accessible_language(view), accessible_semantics, view),
        +[](gpointer data) { delete static_cast<SourceAccessibleRequest *>(data); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *) {
        const auto &request = *static_cast<SourceAccessibleRequest *>(data);
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_SOURCE job=%p stage=begin time_us=%" G_GINT64_FORMAT "\n",
                static_cast<const void *>(&request), g_get_monotonic_time());
        auto delta = source_accessible_delta(request);
        if (g_getenv("HICKORY_A11Y_TRACE_DELTA"))
            g_printerr("A11Y_SOURCE job=%p stage=end time_us=%" G_GINT64_FORMAT "\n",
                static_cast<const void *>(&request), g_get_monotonic_time());
        g_task_return_pointer(task, delta.release(), +[](gpointer data) { delete static_cast<SourceAccessibleDelta *>(data); });
    });
    g_object_unref(task);
}

GtkAccessibleTextInterface *native_accessible_text = nullptr;
using AccessibleModel = std::unique_ptr<GtkTextView, decltype(&g_object_unref)>;
AccessibleModel accessible_model(Editor &editor, std::string_view text, bool full_document = false) {
        auto *model = GTK_TEXT_VIEW(gtk_text_view_new()); g_object_ref_sink(model);
        std::unique_ptr<GtkTextView, decltype(&g_object_unref)> owned(model, g_object_unref);
        gtk_text_view_set_monospace(model, gtk_text_view_get_monospace(editor.view));
        gtk_text_view_set_wrap_mode(model, gtk_text_view_get_wrap_mode(editor.view));
        gtk_text_view_set_left_margin(model, gtk_text_view_get_left_margin(editor.view));
        gtk_text_view_set_right_margin(model, gtk_text_view_get_right_margin(editor.view));
        gtk_text_view_set_indent(model, gtk_text_view_get_indent(editor.view));
        gtk_text_view_set_pixels_above_lines(model, gtk_text_view_get_pixels_above_lines(editor.view));
        gtk_text_view_set_pixels_below_lines(model, gtk_text_view_get_pixels_below_lines(editor.view));
        gtk_text_view_set_pixels_inside_wrap(model, gtk_text_view_get_pixels_inside_wrap(editor.view));
        if (auto *tabs = gtk_text_view_get_tabs(editor.view)) { gtk_text_view_set_tabs(model, tabs); pango_tab_array_free(tabs); }
        gtk_text_buffer_set_text(gtk_text_view_get_buffer(model), text.data(), int(text.size()));
        auto *source_context = gtk_text_view_get_ltr_context(editor.view);
        auto *description = pango_context_get_font_description(source_context);
        auto *tag = gtk_text_buffer_create_tag(gtk_text_view_get_buffer(model), nullptr, "font-desc", description, nullptr);
        if (auto *language = pango_context_get_language(source_context))
            g_object_set(tag, "language", pango_language_to_string(language), nullptr);
        GtkTextIter first_model, last_model;
        gtk_text_buffer_get_bounds(gtk_text_view_get_buffer(model), &first_model, &last_model);
        gtk_text_buffer_apply_tag(gtk_text_view_get_buffer(model), tag, &first_model, &last_model);

        gtk_widget_allocate(GTK_WIDGET(model), gtk_widget_get_width(GTK_WIDGET(editor.view)), (full_document ? G_MAXINT / 4 : gtk_widget_get_height(GTK_WIDGET(editor.view))), -1, nullptr);
        return owned;
}
void source_accessible_text_init(GtkAccessibleTextInterface *api) {
    native_accessible_text = static_cast<GtkAccessibleTextInterface *>(g_type_interface_peek_parent(api));
    api->get_contents = +[](GtkAccessibleText *self, unsigned int start, unsigned int end) -> GBytes * {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_contents(self, start, end);
        if (editor->accessible_payload && editor->accessible_payload->first == start && editor->accessible_payload->last == end)
            return g_bytes_new(editor->accessible_payload->text.data(), editor->accessible_payload->text.size());

        auto *coordinates=editor->accessible_projection();
        if (!coordinates && start<=end && end<=(window_units-2)/2) {
            // A bounded known-head read does not require a whole-file index.
            const auto *source=editor->published_snapshot();
            auto units=std::min(hick_editor_utf16_length(source),size_t(end)*2+2);
            auto text=read(source,0,units);if(!text && units) text=read(source,0,--units);
            if(text) {
                Projection prefix(0);prefix.append(*text);
                const auto count=prefix.boundaries.size()-1;
                const auto *first=g_utf8_offset_to_pointer(prefix.text.data(),std::min<size_t>(start,count));
                const auto *last=g_utf8_offset_to_pointer(prefix.text.data(),std::min<size_t>(end,count));
                g_object_set_data(G_OBJECT(self),"hickory-test-prefix-read",GINT_TO_POINTER(1));
                return g_bytes_new(first,size_t(last-first));
            }
        }
        const auto length = hick_editor_projection_length(coordinates);
        const auto &prepared = editor->accessible_semantics;
        if (prepared && prepared->display && prepared->display->length == length
            && hick_editor_projection_matches(prepared->coordinates.get(), editor->published_snapshot()))
            return accessible_display_bytes(prepared->display, start, end);
        const auto first = editor->accessible_source(std::min<size_t>(start, length));
        const auto last = editor->accessible_source(std::min<size_t>(end, length));
        if (!first || !last || *first > *last) return g_bytes_new(nullptr, 0);
        if (*last - *first > window_units) {
            gtk_accessible_update_state(GTK_ACCESSIBLE(self), GTK_ACCESSIBLE_STATE_BUSY, TRUE, -1);
            return g_bytes_new(nullptr, 0);
        }
        const auto text = read(editor->published_snapshot(), *first, *last);
        if (!text) return g_bytes_new(nullptr, 0);
        Projection display(*first); display.append(*text);
        return g_bytes_new(display.text.data(), display.text.size());
    };
    api->get_contents_at = +[](GtkAccessibleText *self, unsigned int offset, GtkAccessibleTextGranularity granularity,
                               unsigned int *start, unsigned int *end) -> GBytes * {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_contents_at(self, offset, granularity, start, end);
        const auto position = editor->accessible_source(offset);
        const auto *source = editor->published_snapshot();
        size_t row; HickEditorRange line;
        if (!position || hick_editor_line_at(source, *position, &row) != HICK_EDITOR_OK
            || hick_editor_line_utf16(source, row, &line) != HICK_EDITOR_OK) return nullptr;
        if (line.end - line.start > window_units)
            return editor->accessible_semantic_contents(line, offset, granularity, start, end);
        const auto base = editor->accessible_position(line.start);
        const auto text = read(source, line.start, line.end);
        if (!base || !text) return nullptr;
        Projection display(line.start); display.append(*text);
        std::string_view semantic(display.text);
        const bool terminated = !semantic.empty() && semantic.back() == '\n';
        if (terminated) semantic.remove_suffix(1);
        const auto length = display.boundaries.size() - 1 - size_t(terminated);
        const auto local = size_t(offset - *base);
        if (local > length || semantic.size() > G_MAXINT || length >= G_MAXINT) return nullptr;
        const auto answer = [&](size_t first, size_t last) {
            if (start) *start = unsigned(*base + first); if (end) *end = unsigned(*base + last);
            const auto *a = g_utf8_offset_to_pointer(semantic.data(), first);
            const auto *b = g_utf8_offset_to_pointer(semantic.data(), last);
            return g_bytes_new(a, b - a);
        };
        const bool separators = semantic.find("\xe2\x80\xa8") != std::string_view::npos
            || semantic.find("\xe2\x80\xa9") != std::string_view::npos;
        const bool model_only = separators;
        if (!model_only && granularity != GTK_ACCESSIBLE_TEXT_GRANULARITY_LINE) {
            size_t first = local, last = local;
            if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_PARAGRAPH) { first = 0; last = length; }
            else {
                std::vector<PangoLogAttr> attrs(length + 1);
                pango_get_log_attrs(semantic.data(), int(semantic.size()), -1,
                    pango_context_get_language(gtk_text_view_get_ltr_context(editor->view)), attrs.data(), int(attrs.size()));
                if (granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_CHARACTER) {
                    if (last < length) { ++last; while (last < length && !attrs[last].is_cursor_position) ++last; }
                } else {
                    const auto boundary = [&](size_t at) {
                        return granularity == GTK_ACCESSIBLE_TEXT_GRANULARITY_WORD ? attrs[at].is_word_start : attrs[at].is_sentence_start;
                    };
                    while (first && !boundary(first)) --first;
                    if (last < length && boundary(last)) ++last;
                    while (last < length && !boundary(last)) ++last;
                }
            }
            return answer(first, last);
        }
        auto owned = accessible_model(*editor, display.text); auto *model = owned.get();
        GtkTextIter at; gtk_text_buffer_get_iter_at_offset(gtk_text_view_get_buffer(model), &at, int(offset - *base));
        GdkRectangle rect; gtk_text_view_get_iter_location(model, &at, &rect);
        unsigned int first = 0, last = 0;
        auto *result = native_accessible_text->get_contents_at(GTK_ACCESSIBLE_TEXT(model), unsigned(offset - *base), granularity, &first, &last);
        if (start) *start = unsigned(*base + first); if (end) *end = unsigned(*base + last);
        return result;
    };
    api->get_offset = +[](GtkAccessibleText *self, const graphene_point_t *point, unsigned int *offset) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_offset(self, point, offset);
        if (!point || !offset || editor->installing || editor->grouping || editor->pending || editor->preediting || editor->ime_checkpoint) return FALSE;
        unsigned int local = 0;
        if (!native_accessible_text->get_offset(self, point, &local) || local >= editor->boundaries.size()) return FALSE;
        const auto mapped = editor->accessible_position(editor->boundaries[local]);
        if (!mapped) return FALSE;
        *offset = unsigned(*mapped); return TRUE;
    };
    api->get_extents = +[](GtkAccessibleText *self, unsigned int start, unsigned int end, graphene_rect_t *rect) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_extents(self, start, end, rect);
        if (!rect || start > end || editor->installing || editor->grouping || editor->pending || editor->preediting || editor->ime_checkpoint) return FALSE;
        const auto first = editor->accessible_source(start), last = editor->accessible_source(end);
        if (!first || !last) return FALSE;
        const auto native = [&](size_t source) -> std::optional<unsigned int> {
            auto at = canonical_native_boundary(editor->boundaries, editor->native_context_prefix, source);
            if (at == editor->boundaries.end() || *at != source) return {};
            return unsigned(at - editor->boundaries.begin());
        };
        const auto a = native(*first), b = native(*last);
        if (a && b) return native_accessible_text->get_extents(self, *a, *b, rect);
        return FALSE;
    };
    api->get_attributes = +[](GtkAccessibleText *self, unsigned int offset, gsize *n_ranges,
        GtkAccessibleTextRange **ranges, char ***names, char ***values) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_attributes(self, offset, n_ranges, ranges, names, values);
        if (n_ranges) *n_ranges = 0; if (ranges) *ranges = nullptr;
        if (names) *names = nullptr; if (values) *values = nullptr;
        if (editor->installing || editor->grouping || editor->pending || editor->preediting || editor->ime_checkpoint) return FALSE;
        const auto position = editor->accessible_source(offset);
        if (!position) return FALSE;
        auto at = canonical_native_boundary(editor->boundaries, editor->native_context_prefix, *position);
        GtkAccessibleText *query = self;
        std::unique_ptr<GtkTextView, decltype(&g_object_unref)> model(nullptr, g_object_unref);
        size_t base = 0, local = 0, model_length = 0;
        if (at != editor->boundaries.end() && *at == *position) local = at - editor->boundaries.begin();
        else {
            const auto *source = editor->published_snapshot(); size_t line_number = 0; HickEditorRange line;
            if (hick_editor_line_at(source, *position, &line_number) != HICK_EDITOR_OK
                || hick_editor_line_utf16(source, line_number, &line) != HICK_EDITOR_OK) return FALSE;
            if (line.end - line.start > window_units) return FALSE;
            const auto start = editor->accessible_position(line.start);
            const auto text = read(source, line.start, line.end);
            if (!start || !text) return FALSE;
            Projection display(line.start); display.append(*text);
            if (display.text.size() > G_MAXINT || offset < *start) return FALSE;
            model.reset(GTK_TEXT_VIEW(gtk_text_view_new())); g_object_ref_sink(model.get());
            gtk_text_buffer_set_text(gtk_text_view_get_buffer(model.get()), display.text.data(), int(display.text.size()));
            query = GTK_ACCESSIBLE_TEXT(model.get()); base = *start; local = offset - base;
            model_length = display.boundaries.size() - 1;
            if (local > model_length) return FALSE;
        }
        gsize count = 0; GtkAccessibleTextRange *result = nullptr; char **keys = nullptr, **data = nullptr;
        const bool has = native_accessible_text->get_attributes(query, unsigned(local), &count, &result, &keys, &data);
        bool valid = true;
        for (size_t i = 0; i < count; ++i) {
            const auto first = result[i].start, span = result[i].length;
            if (model) {
                if (first > model_length || span > model_length - first) { valid = false; break; }
                result[i].start += base;
            } else {
                if (first >= editor->boundaries.size() || span > editor->boundaries.size() - 1 - first) { valid = false; break; }
                const auto a = editor->accessible_position(editor->boundaries[first]);
                const auto b = editor->accessible_position(editor->boundaries[first + span]);
                if (!a || !b || *b < *a) { valid = false; break; }
                result[i].start = *a; result[i].length = *b - *a;
            }
        }
        if (!valid) { g_free(result); g_strfreev(keys); g_strfreev(data); return FALSE; }
        if (n_ranges) *n_ranges = count;
        if (ranges) *ranges = result; else g_free(result);
        if (names) *names = keys; else g_strfreev(keys);
        if (values) *values = data; else g_strfreev(data);
        return has;
    };
    api->get_caret_position = +[](GtkAccessibleText *self) -> unsigned int {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_caret_position(self);
        return static_cast<unsigned int>(editor->accessible_position(editor->accessible_selection().caret).value_or(0));
    };
    api->get_selection = +[](GtkAccessibleText *self, gsize *count, GtkAccessibleTextRange **ranges) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->get_selection(self, count, ranges);
        if (count) *count = 0; if (ranges) *ranges = nullptr;
        const auto selection = editor->accessible_selection();
        const auto first = editor->accessible_position(std::min(selection.anchor, selection.caret));
        const auto last = editor->accessible_position(std::max(selection.anchor, selection.caret));
        if (!first || !last || *first == *last) return FALSE;
        if (count) *count = 1;
        if (ranges) { *ranges = g_new(GtkAccessibleTextRange, 1); **ranges = {*first, *last - *first}; }
        return TRUE;
    };
    api->set_caret_position = +[](GtkAccessibleText *self, unsigned int offset) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->set_caret_position(self, offset);
        if (editor->installing || editor->grouping || editor->pending || editor->preediting || editor->ime_checkpoint) return FALSE;
        const auto source = editor->accessible_source(offset); size_t line;
        if (!source || hick_editor_line_at(editor->snapshot.get(), *source, &line) != HICK_EDITOR_OK) return FALSE;
        const auto changed = editor->show(line, *source);
        if (changed) editor->accessible_last = {*source, *source};
        return changed;
    };
    api->set_selection = +[](GtkAccessibleText *self, gsize index, GtkAccessibleTextRange *range) -> gboolean {
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(self), owner_key));
        if (!editor) return native_accessible_text->set_selection(self, index, range);
        if (!range || index || editor->installing || editor->grouping || editor->pending || editor->preediting || editor->ime_checkpoint) return FALSE;
        const auto length = hick_editor_projection_length(editor->accessible_projection());
        if (range->start > length || range->length > length - range->start) return FALSE;
        const auto first = editor->accessible_source(range->start), last = editor->accessible_source(range->start + range->length);
        size_t line;
        if (!first || !last || hick_editor_line_at(editor->snapshot.get(), *first, &line) != HICK_EDITOR_OK) return FALSE;
        const auto changed = editor->show(line, *first, *last);
        if (changed) editor->accessible_last = {*last, *first};
        return changed;
    };
}
#else
void Editor::accessibility_changed() {}
#endif
void Editor::release_ime() {
    if (ime_idle) g_source_remove(std::exchange(ime_idle, 0));
    for (const auto [signal, hook] : ime_hooks) g_signal_remove_emission_hook(signal, hook);
    ime_hooks.clear();
    if (ime_context) {
        g_signal_handlers_disconnect_by_data(ime_context, this);
        g_object_remove_weak_pointer(G_OBJECT(ime_context), reinterpret_cast<gpointer*>(&ime_context));
        ime_context = nullptr;
    }
}

void Editor::attach_ime() {
    const std::unique_ptr<GListModel, decltype(&g_object_unref)> controllers(
        gtk_widget_observe_controllers(GTK_WIDGET(view)), g_object_unref);
    for (guint i = 0; i < g_list_model_get_n_items(controllers.get()); ++i) {
        const std::unique_ptr<GObject, decltype(&g_object_unref)> controller(
            G_OBJECT(g_list_model_get_item(controllers.get(), i)), g_object_unref);
        if (GTK_IS_EVENT_CONTROLLER_KEY(controller.get())) {
            ime_context = gtk_event_controller_key_get_im_context(GTK_EVENT_CONTROLLER_KEY(controller.get()));
            if (ime_context) break;
        }
    }
    if (!ime_context) return;
    g_object_add_weak_pointer(G_OBJECT(ime_context), reinterpret_cast<gpointer*>(&ime_context));
    for (const auto* name : {"preedit-start", "commit"}) {
        const auto signal = g_signal_lookup(name, GTK_TYPE_IM_CONTEXT);
        const auto hook = g_signal_add_emission_hook(signal, 0, +[](GSignalInvocationHint* hint, guint count, const GValue* values, gpointer data) -> gboolean {
            auto& editor = *static_cast<Editor*>(data);
            if (!count || g_value_get_object(values) != editor.ime_context) return TRUE;
            if (g_str_equal(g_signal_name(hint->signal_id), "preedit-start")) editor.begin_ime();
            else if (editor.ime_checkpoint) {
                if (editor.ime_idle) g_source_remove(std::exchange(editor.ime_idle, 0));
                editor.ime_committing = true;
            }
            return TRUE;
        }, this, nullptr);
        if (hook) ime_hooks.emplace_back(signal, hook);
    }
    g_signal_connect(ime_context, "preedit-end", G_CALLBACK(+[](GtkIMContext*, gpointer data) {
        auto& editor = *static_cast<Editor*>(data);
        if (!editor.ime_checkpoint || editor.ime_committing || editor.ime_idle) return;
        editor.ime_idle = g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, +[](gpointer data) -> gboolean {
            auto& editor = *static_cast<Editor*>(data);
            editor.ime_idle = 0;
            if (editor.ime_checkpoint && !editor.ime_committing) editor.finish_ime(nullptr);
            return G_SOURCE_REMOVE;
        }, &editor, nullptr);
    }), this);
    g_signal_connect_after(ime_context, "commit", G_CALLBACK(+[](GtkIMContext*, const char* text, gpointer data) {
        auto& editor = *static_cast<Editor*>(data);
        if (!editor.ime_committing) return;
        editor.ime_candidate += text ? text : "";
        if (editor.ime_idle) g_source_remove(std::exchange(editor.ime_idle, 0));
        // GTK may finish changing marks in another commit handler. Reconcile
        // once the complete native emission has returned, retaining the draft
        // checkpoint and authoritative permission check until then.
        editor.ime_idle = g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, +[](gpointer data) -> gboolean {
            auto& editor = *static_cast<Editor*>(data);
            editor.ime_idle = 0;
            auto candidate = std::exchange(editor.ime_candidate, {});
            editor.finish_ime(candidate.c_str());
            return G_SOURCE_REMOVE;
        }, &editor, nullptr);
    }), this);
}

void Editor::begin_ime() {
    if (ime_committing) {
        auto candidate = std::exchange(ime_candidate, {});
        finish_ime(candidate.c_str());
    }
    if (ime_idle) g_source_remove(std::exchange(ime_idle, 0));
    if (!ime_checkpoint && !installing && !grouping && !pending && gtk_text_view_get_editable(view))
        ime_checkpoint = checkpoint();
    if (ime_checkpoint) {
        preediting = true;
        update_history_actions();
    }
}

void Editor::finish_ime(const char* candidate) {
    if (ime_idle) g_source_remove(std::exchange(ime_idle, 0));
    ime_committing = false;
    ime_candidate.clear();
    if (!ime_checkpoint) return;
    auto before = std::move(*ime_checkpoint);
    ime_checkpoint.reset();
    preediting = false;
    const bool current = hick_editor_snapshot_matches(before.source.get(), snapshot.get());
    const auto first = std::min(before.selection.anchor, before.selection.caret);
    const auto last = std::max(before.selection.anchor, before.selection.caret);
    const auto inserted = candidate && *candidate ? native_input(first, candidate) : std::nullopt;
#ifdef HICK_EDITOR_GTK_COLLABORATION
    const auto history_before = replica ? relative_selection(before.source.get(), before.selection) : std::nullopt;
#endif
    const bool applied = current && gtk_text_view_get_editable(view) && inserted
        && replace_source(before.source.get(), first, last, *inserted);
    if (applied) {
        rich_changed();
        const auto caret = first + utf16_units(*inserted);
#ifdef HICK_EDITOR_GTK_COLLABORATION
        if (replica && history_before) {
            const auto after = relative_selection(snapshot.get(), Selection{caret, caret});
            const auto token = hick_editor_replica_history_token(replica.get(), true);
            if (token && after) composition_selections[token] = {*history_before, *after};
        }
#endif
        size_t row = 0;
        if (hick_editor_line_at(snapshot.get(), caret, &row) != HICK_EDITOR_OK || !show(row, caret)) show(0);
        if (!is_collaborative()) { pending = std::move(before); finish_action(); }
    } else if (!current || !show_checkpoint(before)) show(0);
    update_history_actions();
    schedule_scroll();
    schedule_presence();
}

struct SourceSelectionContent {
    GdkContentProvider parent;
    struct Value { Snapshot source; HickEditorRange range; } *value;
};
using SourceSelectionContentClass = GdkContentProviderClass;
G_DEFINE_TYPE(SourceSelectionContent, source_selection_content, GDK_TYPE_CONTENT_PROVIDER)
void source_selection_content_init(SourceSelectionContent *content) { content->value = nullptr; }
void source_selection_content_class_init(SourceSelectionContentClass *klass) {
    G_OBJECT_CLASS(klass)->finalize = +[](GObject *object) {
        delete reinterpret_cast<SourceSelectionContent *>(object)->value;
        G_OBJECT_CLASS(source_selection_content_parent_class)->finalize(object);
    };
    klass->ref_formats = +[](GdkContentProvider *) { return gdk_content_formats_new_for_gtype(G_TYPE_STRING); };
    klass->get_value = +[](GdkContentProvider *provider, GValue *value, GError **error) -> gboolean {
        auto *data = reinterpret_cast<SourceSelectionContent *>(provider)->value;
        if (!data || !G_VALUE_HOLDS_STRING(value)) {
            g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED, "Source selection is available as text"); return FALSE;
        }
        const auto length = data->range.end - data->range.start;
        auto *text = static_cast<char *>(g_malloc(length + 1));
        if (hick_editor_read_utf8(data->source.get(), data->range.start, data->range.end,
                reinterpret_cast<uint8_t *>(text), length) != HICK_EDITOR_OK || std::memchr(text, '\0', length)) {
            g_free(text); g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA, "Source selection cannot be exported as text"); return FALSE;
        }
        text[length] = '\0'; g_value_take_string(value, text); return TRUE;
    };
}

void Editor::release_primary() {
    if (primary_idle) g_source_remove(std::exchange(primary_idle, 0));
    if (primary_clipboard) {
        g_signal_handlers_disconnect_by_data(primary_clipboard, this);
        if (primary_content && gdk_clipboard_get_content(primary_clipboard) == primary_content)
            gdk_clipboard_set_content(primary_clipboard, nullptr);
    }
    g_clear_object(&primary_content);
    g_clear_object(&primary_clipboard);
}

void Editor::schedule_primary() {
    if (!primary_clipboard || primary_idle) return;
    primary_idle = g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, +[](gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        editor.primary_idle = 0; editor.publish_primary(); return G_SOURCE_REMOVE;
    }, this, nullptr);
}

void Editor::publish_primary() {
    if (!primary_clipboard || installing || grouping || pending || ime_checkpoint || preediting) return;
    const auto selected = selection();
    const auto [first, last] = std::minmax(selected.anchor, selected.caret);
    const bool guarded = std::exchange(primary_changing, true);
    if (first == last) {
        if (primary_content && gdk_clipboard_get_content(primary_clipboard) == primary_content)
            gdk_clipboard_set_content(primary_clipboard, nullptr);
        g_clear_object(&primary_content);
    } else {
        auto retained = retain_source(); HickEditorRange range;
        if (retained && hick_editor_snapshot_matches(retained.get(), snapshot.get())
            && hick_editor_utf8_range(retained.get(), first, last, &range) == HICK_EDITOR_OK) {
            auto *previous = primary_content ? reinterpret_cast<SourceSelectionContent *>(primary_content)->value : nullptr;
            if (!previous || !hick_editor_snapshot_matches(previous->source.get(), retained.get())
                || previous->range.start != range.start || previous->range.end != range.end) {
                auto *content = reinterpret_cast<SourceSelectionContent *>(g_object_new(source_selection_content_get_type(), nullptr));
                content->value = new SourceSelectionContent::Value{std::move(retained), range};
                if (gdk_clipboard_set_content(primary_clipboard, GDK_CONTENT_PROVIDER(content))) {
                    g_clear_object(&primary_content); primary_content = GDK_CONTENT_PROVIDER(content);
                } else g_object_unref(content);
            }
        }
    }
    primary_changing = guarded;
}


Selection Editor::selection() const {
    if (ime_checkpoint) return ime_checkpoint->selection;
    if (whole_selection) return {hick_editor_utf16_length(snapshot.get()), 0};
    if (parked)
        return *parked;
    GtkTextIter anchor, caret;
    gtk_text_buffer_get_iter_at_mark(buffer, &anchor, gtk_text_buffer_get_selection_bound(buffer));
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    return {boundaries.at(gtk_text_iter_get_offset(&anchor)),
            boundaries.at(gtk_text_iter_get_offset(&caret))};
}

void Editor::select_all() {
    if (preediting && !installing)
        return;
    GtkTextIter first, last;
    gtk_text_buffer_get_bounds(buffer, &first, &last);
    if (native_context_prefix) gtk_text_buffer_get_iter_at_offset(buffer, &first, int(native_context_prefix));
    const bool was_installing = std::exchange(installing, true);
    gtk_text_buffer_select_range(buffer, &first, &last);
    parked.reset();
    whole_selection = !gtk_text_iter_equal(&first, &last);
    ++selection_version;
    installing = was_installing;
    schedule_primary();
    schedule_presence();
}

void Editor::clipboard(bool cut) {
    if (installing || grouping || (cut && (preediting || !gtk_text_view_get_editable(view))))
        return;
    const auto [anchor, caret] = selection();
    const auto first = whole_selection ? 0 : std::min(anchor, caret);
    const auto last = whole_selection ? hick_editor_utf16_length(snapshot.get()) : std::max(anchor, caret);
    if (first == last)
        return;
    HickEditorRange byte_range;
    if (hick_editor_utf8_range(snapshot.get(), first, last, &byte_range) != HICK_EDITOR_OK)
        return;
    const auto length = byte_range.end - byte_range.start;
    std::unique_ptr<uint8_t, decltype(&g_free)> text(
        static_cast<uint8_t *>(g_malloc(length)), g_free);
    if (hick_editor_read_utf8(snapshot.get(), byte_range.start, byte_range.end, text.get(), length) != HICK_EDITOR_OK ||
        std::memchr(text.get(), '\0', length)) {
        gtk_widget_error_bell(GTK_WIDGET(view));
        return;
    }

    // Let the clipboard own the source allocation while it advertises these bytes.
    auto *transferred = g_bytes_new_take(text.release(), length);
    auto *provider = gdk_content_provider_new_for_bytes("text/plain;charset=utf-8", transferred);
    g_bytes_unref(transferred);
    const bool stored = gdk_clipboard_set_content(gtk_widget_get_clipboard(GTK_WIDGET(view)), provider);
    g_object_unref(provider);
    if (cut && stored) {
        if (parked) {
            replace_selection({});
        } else {
            gtk_text_buffer_delete_selection(buffer, TRUE, TRUE);
            gtk_text_view_scroll_mark_onscreen(view, gtk_text_buffer_get_insert(buffer));
        }
    }
}

void Editor::paste() {
    if (installing || grouping || preediting || !gtk_text_view_get_editable(view))
        return;

    struct Request {
        GWeakRef view;
        Snapshot revision;
        size_t version;

        Request(GtkTextView *widget, HickEditorSnapshot *source, size_t version)
            : revision(source, hick_editor_release), version(version) {
            g_weak_ref_init(&view, G_OBJECT(widget));
        }

        ~Request() { g_weak_ref_clear(&view); }
    };

    auto *request = new Request(view, retain_source().release(), ++selection_version);
    auto *clipboard = gtk_widget_get_clipboard(GTK_WIDGET(view));
    gdk_clipboard_read_text_async(clipboard, nullptr, +[](GObject *object, GAsyncResult *result, gpointer data) {
        const std::unique_ptr<Request> request(static_cast<Request *>(data));
        const std::unique_ptr<char, decltype(&g_free)> text(
            gdk_clipboard_read_text_finish(GDK_CLIPBOARD(object), result, nullptr), g_free);
        auto *widget = g_weak_ref_get(&request->view);
        if (!widget)
            return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor && text && *text && editor->selection_version == request->version &&
            hick_editor_snapshot_matches(editor->snapshot.get(), request->revision.get()))
            editor->replace_selection(text.get());
        g_object_unref(widget);
    }, request);
}

void Editor::replace_selection(std::string_view text) {
    if (installing || grouping)
        return;
    const auto [anchor, caret] = selection();
    const auto first = whole_selection ? 0 : std::min(anchor, caret);
    const auto last = whole_selection ? hick_editor_utf16_length(snapshot.get()) : std::max(anchor, caret);
    replace_range(snapshot.get(), first, last, text);
}

bool Editor::insert_oversized(std::string_view text) {
    if (installing || grouping || pending || preediting || parked || whole_selection || boundaries.empty())
        return false;
    const auto [anchor, caret] = selection();
    const auto retained = boundaries.back() - boundaries.front();
    const auto available = window_units - std::min(window_units, retained);
    if (text.size() <= available / 2 || text.find('\r') != std::string_view::npos ||
        !g_utf8_validate(text.data(), text.size(), nullptr))
        return false;
    const auto inserted = native_input(caret, text);
    if (!inserted)
        return false;
    const auto length = utf16_units(*inserted);
    if (length <= available)
        return false;
    // GtkTextView inserts at the caret and leaves the selection bound in place.
    const auto anchor_after = anchor == caret ? std::nullopt : std::optional{anchor + (anchor > caret ? length : 0)};
    replace_range(snapshot.get(), caret, caret, *inserted, anchor_after);
    return true;
}

bool Editor::replace_range(const HickEditorSnapshot *base, size_t first, size_t last, std::string_view text,
                           std::optional<size_t> anchor_after) {
    if (installing || grouping || pending || preediting || !gtk_text_view_get_editable(view) ||
        (first == last && text.empty()) ||
        !hick_editor_snapshot_matches(snapshot.get(), base) ||
        (!text.empty() && !g_utf8_validate(text.data(), text.size(), nullptr)))
        return false;
    auto before = checkpoint();
    if (!replace_source(base, first, last, text))
        return false;
    rich_changed();
    auto inserted_end = first + utf16_units(text);
    if (inserted_end > 0 && read(snapshot.get(), inserted_end - 1, inserted_end) == "\r" &&
        read(snapshot.get(), inserted_end, inserted_end + 1) == "\n")
        ++inserted_end;
    size_t line;
    if (hick_editor_line_at(snapshot.get(), inserted_end, &line) != HICK_EDITOR_OK ||
        !show(line, inserted_end, anchor_after)) {
        if (is_collaborative())
            show(0);
        else
            restore(before);
        return false;
    }
    if (is_collaborative()) {
        update_history_actions();
    } else {
        pending = std::move(before);
        finish_action();
    }
    return true;
}
bool splits_crlf(const HickEditorSnapshot *source, size_t point, size_t length) {
    return point > 0 && point < length && read(source, point - 1, point + 1) == "\r\n";
}

FindResult find_literal(const FindRequest &request, GCancellable *cancel) {
    const auto *source = request.source.get();
    const auto length = hick_editor_utf16_length(source);
    if (request.query.empty() || length == 0)
        return {};
    const bool backward = request.mode == FindMode::Previous;
    const bool batch = request.mode == FindMode::ReplaceAll;
    const auto width = utf16_units(request.query);
    const auto lookahead = (request.match_case ? width : width * 2) - 1;
    const auto scalar_floor = [source](size_t point) {
        size_t ignored = 0;
        return hick_editor_line_at(source, point, &ignored) == HICK_EDITOR_OK ? point : point - 1;
    };
    const bool native_exact = !backward && request.match_case;
    std::unique_ptr<GRegex, decltype(&g_regex_unref)> expression(nullptr, g_regex_unref);
    if (!native_exact) {
        const std::unique_ptr<gchar, decltype(&g_free)> escaped(
            g_regex_escape_string(request.query.data(), request.query.size()), g_free);
        const auto pattern = backward ? "(?=(" + std::string(escaped.get()) + "))" : std::string(escaped.get());
        const auto flags = request.match_case ? GRegexCompileFlags{} : G_REGEX_CASELESS;
        expression.reset(g_regex_new(pattern.c_str(), flags, GRegexMatchFlags{}, nullptr));
        if (!expression)
            return {};
    }

    FindResult result;
    const auto scan = [&](size_t low, size_t high, size_t ceiling) {
        constexpr size_t step = 65'536;
        for (auto edge = backward ? high : low; backward ? edge > low : edge < high;) {
            if (g_cancellable_is_cancelled(cancel))
                return;
            const auto first = backward ? scalar_floor(edge - std::min(step, edge - low)) : edge;
            const auto cut = backward ? edge : scalar_floor(edge + std::min(step, high - edge));
            const auto end = scalar_floor(cut + std::min(lookahead, ceiling - cut));
            std::optional<HickEditorRange> found;
            auto add = [&](HickEditorRange span) {
                if (span.start >= cut || g_cancellable_is_cancelled(cancel))
                    return false;
                if (!batch) {
                    found = span;
                    return backward;
                }
                if (result.matches.size() == find_limit) {
                    result.excess = true;
                    return false;
                }
                result.matches.push_back(span);
                return true;
            };
            if (native_exact) {
                hick_editor_visit_literal_utf16(source, first, end, bytes(request.query), request.query.size(),
                    &add, +[](void *state, HickEditorRange span) {
                        return (*static_cast<decltype(add) *>(state))(span);
                    });
            } else if (const auto window = read(source, first, end)) {
                GMatchInfo *info = nullptr;
                g_regex_match_full(expression.get(), window->data(), window->size(), 0,
                    GRegexMatchFlags{}, &info, nullptr);
                const std::unique_ptr<GMatchInfo, decltype(&g_match_info_free)> matches(info, g_match_info_free);
                size_t at = 0, units = first;
                while (info && g_match_info_matches(info)) {
                    gint begin = 0, finish = 0;
                    if (!g_match_info_fetch_pos(info, backward ? 1 : 0, &begin, &finish) || begin < 0 || finish < begin)
                        break;
                    const std::string_view text(*window);
                    units += utf16_units(text.substr(at, begin - at));
                    at = begin;
                    if (!add({units, units + utf16_units(text.substr(begin, finish - begin))}))
                        break;
                    g_match_info_next(info, nullptr);
                }
            }
            if (found) {
                result.matches.push_back(*found);
                return;
            }
            if (result.excess)
                return;
            edge = backward ? first : result.matches.empty() ? cut : std::max(cut, result.matches.back().end);
        }
    };
    if (batch) {
        scan(0, length, length);
    } else if (backward) {
        const auto origin = std::min(request.selection.anchor, request.selection.caret);
        scan(0, origin, origin);
        if (result.matches.empty())
            scan(0, length, length);
    } else {
        const auto origin = std::max(request.selection.anchor, request.selection.caret);
        scan(origin, length, length);
        if (result.matches.empty())
            scan(0, origin, length);
    }
    return result;
}

bool Editor::search_ready() const {
    return !installing && !grouping && !pending && !preediting;
}

bool Editor::can_replace_match() const {
    if (!search_ready() || !gtk_text_view_get_editable(view) || !find_match ||
        !hick_editor_snapshot_matches(snapshot.get(), find_source.get()))
        return false;
    const auto selected = selection();
    return selected.anchor == find_match->start && selected.caret == find_match->end;
}

void Editor::update_find_actions() {
    if (!find_panel)
        return;
    gtk_widget_set_sensitive(find_replace, can_replace_match());
    gtk_widget_set_sensitive(find_replace_all, search_ready() && gtk_text_view_get_editable(view) &&
        !find_job && *gtk_editable_get_text(GTK_EDITABLE(find_query)));
}

void Editor::stop_find() {
    if (find_job) {
        g_cancellable_cancel(find_job.get());
        find_job.reset();
    }
    find_source.reset();
    find_match.reset();
    gtk_label_set_text(find_status, "");
    update_find_actions();
}

void Editor::open_find() {
    if (preediting)
        return;
    close_rich_preview();
    gtk_widget_set_visible(find_panel, TRUE);
    gtk_widget_grab_focus(GTK_WIDGET(find_query));
    gtk_editable_select_region(GTK_EDITABLE(find_query), 0, -1);
    update_find_actions();
}

void Editor::close_find() {
    stop_find();
    gtk_widget_set_visible(find_panel, FALSE);
    gtk_widget_grab_focus(GTK_WIDGET(view));
}

void Editor::run_find(FindMode mode) {
    stop_find();
    const auto *query = gtk_editable_get_text(GTK_EDITABLE(find_query));
    if (!search_ready() || !*query || (mode == FindMode::ReplaceAll && !gtk_text_view_get_editable(view)))
        return;
    find_job.reset(g_cancellable_new());
    gtk_label_set_text(find_status, mode == FindMode::ReplaceAll ? "Finding matches…" : "Finding…");
    update_find_actions();
    auto *task = g_task_new(nullptr, find_job.get(), +[](GObject *, GAsyncResult *answer, gpointer) {
        auto *task = G_TASK(answer);
        auto &request = *static_cast<FindRequest *>(g_task_get_task_data(task));
        std::unique_ptr<FindResult> result(static_cast<FindResult *>(g_task_propagate_pointer(task, nullptr)));
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget)
            return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor && editor->find_job.get() == g_task_get_cancellable(task)) {
            editor->find_job.reset();
            if (result)
                editor->finish_find(request, std::move(*result));
            editor->update_find_actions();
        }
        g_object_unref(widget);
    }, nullptr);
    g_task_set_task_data(task, new FindRequest(view, retain_source(), selection_version, selection(), query,
        gtk_editable_get_text(GTK_EDITABLE(find_replacement)), gtk_check_button_get_active(find_case), mode),
        +[](gpointer data) { delete static_cast<FindRequest *>(data); });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *cancel) {
        auto *result = new FindResult(find_literal(*static_cast<const FindRequest *>(data), cancel));
        g_task_return_pointer(task, result, +[](gpointer result) { delete static_cast<FindResult *>(result); });
    });
    g_object_unref(task);
}

void Editor::finish_find(FindRequest &request, FindResult result) {
    const bool batch = request.mode == FindMode::ReplaceAll;
    if (!search_ready() || !hick_editor_snapshot_matches(snapshot.get(), request.source.get()) ||
        (!batch && selection_version != request.selection_version) ||
        (batch && !gtk_text_view_get_editable(view))) {
        gtk_label_set_text(find_status, "Source or selection changed. Find again.");
    } else if (result.excess) {
        gtk_label_set_text(find_status, "Too many matches. Narrow your search before replacing.");
    } else if (result.matches.empty()) {
        gtk_label_set_text(find_status, "No matches.");
    } else if (batch) {
        const auto status = replace_matches(request.source.get(), result.matches, request.replacement)
            ? "Replaced " + std::to_string(result.matches.size()) + " matches."
            : "The replacement could not be applied.";
        gtk_label_set_text(find_status, status.c_str());
    } else {
        const auto range = result.matches.front();
        size_t row = 0;
        if (hick_editor_line_at(snapshot.get(), range.end, &row) != HICK_EDITOR_OK || !show(row, range.end, range.start)) {
            gtk_label_set_text(find_status, "The match could not be shown.");
            return;
        }
        find_source = std::move(request.source);
        find_match = range;
        gtk_label_set_text(find_status, "");
    }
}

void Editor::replace_current_match() {
    if (!can_replace_match())
        return;
    const auto range = *find_match;
    const std::string text(gtk_editable_get_text(GTK_EDITABLE(find_replacement)));
    const auto length = hick_editor_utf16_length(snapshot.get());
    const bool accepted = !splits_crlf(snapshot.get(), range.start, length) && !splits_crlf(snapshot.get(), range.end, length) &&
        (read(snapshot.get(), range.start, range.end) == text || replace_range(find_source.get(), range.start, range.end, text));
    stop_find();
    gtk_label_set_text(find_status, accepted ? "Replaced match." : "The replacement could not be applied.");
}

bool Editor::replace_matches(const HickEditorSnapshot *base, std::span<const HickEditorRange> matches, std::string_view text) {
    if (!search_ready() || !gtk_text_view_get_editable(view) ||
        !hick_editor_snapshot_matches(snapshot.get(), base) || text.size() > G_MAXUINT32)
        return false;

    const auto length = hick_editor_utf16_length(base);
    const auto replacement_width = static_cast<int64_t>(utf16_units(text));
    std::vector<HickEditorRange> edits;
    std::vector<uint8_t> packed;
    const auto word = [&](uint32_t value) {
        for (unsigned shift = 0; shift < 32; shift += 8)
            packed.push_back(static_cast<uint8_t>(value >> shift));
    };
    for (const auto range : matches) {
        if (range.end > G_MAXUINT32 || splits_crlf(base, range.start, length) || splits_crlf(base, range.end, length))
            return false;
        if (read(base, range.start, range.end) == text)
            continue;
        edits.push_back(range);
        word(range.start);
        word(range.end);
        word(0);
        word(text.size());
    }
    if (edits.empty())
        return true;
    packed.insert(packed.end(), text.begin(), text.end());
    auto before = checkpoint();
    const auto translate = [&](size_t point) {
        int64_t delta = 0;
        for (const auto range : edits) {
            if (point <= range.start)
                break;
            if (point < range.end)
                return size_t(int64_t(range.start) + delta + replacement_width);
            delta += replacement_width - int64_t(range.end - range.start);
        }
        return size_t(int64_t(point) + delta);
    };
    Selection selected{translate(before.selection.anchor), translate(before.selection.caret)};
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (replica) {
        const std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)> packet(
            hick_editor_replica_replace_utf16_many(replica.get(), base, packed.data(), packed.size(), edits.size()),
            hick_editor_blob_close);
        if (!packet)
            return false;
        queue_local_update(packet.get());
    } else
#endif
    if (hick_editor_replace_utf16_many(source.get(), base, packed.data(), packed.size(), edits.size()) != HICK_EDITOR_OK)
        return false;
    snapshot = retain_source();
    rich_changed();
    const auto current_length = hick_editor_utf16_length(snapshot.get());
    selected.anchor += splits_crlf(snapshot.get(), selected.anchor, current_length);
    selected.caret += splits_crlf(snapshot.get(), selected.caret, current_length);
    size_t row = 0;
    if (hick_editor_line_at(snapshot.get(), selected.caret, &row) == HICK_EDITOR_OK) {
        if (!show(row, selected.caret, selected.anchor))
            show(row);
    }
    if (is_collaborative()) {
#ifdef HICK_EDITOR_GTK_COLLABORATION
        refresh_peer_carets();
#endif
        schedule_presence();
        update_history_actions();
    } else {
        pending = std::move(before);
        finish_action();
    }
    return true;
}
#ifdef HICK_EDITOR_GTK_MARKDOWN
bool Editor::enable_tables(bool enabled) {
    if (enabled == tables_enabled)
        return true;
    tables_enabled = enabled;
    if (enabled)
        schedule_rich();
    else if (!equation_renderer)
        release_rich();
    else if (!preview_is_equation)
        close_rich_preview();
    return true;
}

void Editor::close_rich_preview() {
    preview_is_equation = false;
    opening_table_rows.reset();
    if (auto *popover = std::exchange(rich_popover, nullptr)) {
        gtk_popover_popdown(GTK_POPOVER(popover));
        gtk_widget_unparent(popover);
    }
}

void Editor::release_rich() {
    close_rich_preview();
    if (rich_timer)
        g_source_remove(std::exchange(rich_timer, 0));
    rich_index.reset();
    rich_index_includes_math = false;
    rich_index_opening = false;
    rich_needs_opening = true;
}

void Editor::rich_changed() {
    cancel_obsolete_native_rows();
    accessibility_changed();
    retire_prose();
    release_rich();
    schedule_rich();
}

void Editor::schedule_rich(guint delay) {
    if ((!tables_enabled && !equation_renderer) || rich_timer ||
        (rich_needs_opening ? rich_opening_worker : rich_exact_worker) ||
        (rich_index && !rich_index_opening && (rich_index_includes_math || !equation_renderer)))
        return;
    rich_timer = g_timeout_add(delay, +[](gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        editor.rich_timer = 0;
        editor.index_rich(editor.rich_needs_opening);
        return G_SOURCE_REMOVE;
    }, this);
}

void Editor::index_rich(bool opening) {
    struct Request {
        Snapshot source;
        GWeakRef view;
        bool math;
        bool opening;

        Request(GtkTextView *widget, HickEditorSnapshot *revision, bool math, bool opening)
            : source(revision, hick_editor_release), math(math), opening(opening) {
            g_weak_ref_init(&view, G_OBJECT(widget));
        }
        ~Request() { g_weak_ref_clear(&view); }
    };
    (opening ? rich_opening_worker : rich_exact_worker) = true;
    auto *task = g_task_new(nullptr, nullptr, +[](GObject *, GAsyncResult *result, gpointer) {
        auto *task = G_TASK(result);
        auto &request = *static_cast<Request *>(g_task_get_task_data(task));
        std::unique_ptr<HickEditorTableIndex, decltype(&hick_editor_table_index_close)> index(
            static_cast<HickEditorTableIndex *>(g_task_propagate_pointer(task, nullptr)),
            hick_editor_table_index_close);
        auto *widget = g_weak_ref_get(&request.view);
        if (!widget)
            return;
        auto *editor = static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
        if (editor) {
            (request.opening ? editor->rich_opening_worker : editor->rich_exact_worker) = false;
            if (editor->tables_enabled || editor->equation_renderer) {
                const bool current = request.math == bool(editor->equation_renderer) &&
                    hick_editor_snapshot_matches(editor->snapshot.get(), request.source.get());
                // Adding a renderer must not downgrade an already exact table index.
                if (current && index && (!request.opening || !editor->rich_index || editor->rich_index_opening)) {
                    editor->rich_index = std::move(index);
                    editor->rich_index_includes_math = request.math;
                    editor->rich_index_opening = request.opening;
                    if (!request.opening && editor->opening_table_rows &&
                        !editor->show_table_preview(editor->opening_table_rows))
                        editor->close_rich_preview();
                }
                if (current && request.opening)
                    editor->rich_needs_opening = false;
                editor->schedule_rich(current && request.opening ? 1 : 90);
            }
        }
        g_object_unref(widget);
    }, nullptr);
    g_task_set_task_data(task, new Request(view, retain_source().release(), bool(equation_renderer), opening),
                         +[](gpointer data) {
        delete static_cast<Request *>(data);
    });
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *) {
        const auto &request = *static_cast<Request *>(data);
        auto *index = request.opening ? hick_editor_table_index_opening(request.source.get(), request.math)
                    : request.math ? hick_editor_table_index_with_math(request.source.get())
                                   : hick_editor_table_index(request.source.get());
        g_task_return_pointer(task, index, +[](gpointer result) {
            hick_editor_table_index_close(static_cast<HickEditorTableIndex *>(result));
        });
    });
    g_object_unref(task);
}

std::optional<GdkRectangle> Editor::preview_anchor() const {
    if (parked || whole_selection || installing || grouping || !gtk_widget_get_mapped(GTK_WIDGET(view)))
        return std::nullopt;
    GtkTextIter caret;
    GdkRectangle point, visible;
    gtk_text_buffer_get_iter_at_mark(buffer, &caret, gtk_text_buffer_get_insert(buffer));
    gtk_text_view_get_iter_location(view, &caret, &point);
    gtk_text_view_get_visible_rect(view, &visible);
    point.width = std::max(point.width, 1);
    if (!gdk_rectangle_intersect(&visible, &point, nullptr))
        return std::nullopt;
    gtk_text_view_buffer_to_window_coords(view, GTK_TEXT_WINDOW_WIDGET, point.x, point.y, &point.x, &point.y);
    return point;
}

void Editor::open_preview(GtkWidget *content, const GdkRectangle &anchor, bool equation) {
    close_rich_preview();
    preview_is_equation = equation;
    rich_popover = gtk_popover_new();
    g_object_set_data_full(G_OBJECT(rich_popover), "hick-editor-preview-revision", retain_source().release(),
        +[](gpointer pointer) { hick_editor_release(static_cast<HickEditorSnapshot *>(pointer)); });
    gtk_popover_set_child(GTK_POPOVER(rich_popover), content);
    gtk_widget_set_parent(rich_popover, GTK_WIDGET(view));
    gtk_popover_set_pointing_to(GTK_POPOVER(rich_popover), &anchor);
    gtk_popover_popup(GTK_POPOVER(rich_popover));
}

bool Editor::show_table_preview(std::optional<HickEditorRange> upgrade) {
    if (!tables_enabled || !rich_index || (upgrade && !rich_popover))
        return false;
    const auto anchor = preview_anchor();
    if (!anchor)
        return false;
    size_t line;
    if (hick_editor_line_at(snapshot.get(), selection().caret, &line) != HICK_EDITOR_OK)
        return false;
    size_t first = 0;
    size_t end = hick_editor_table_index_count(rich_index.get());
    HickEditorTableInfo table;
    while (first < end) {
        const auto item = first + (end - first) / 2;
        if (!hick_editor_table_index_info(rich_index.get(), item, &table))
            return false;
        if (table.end_line <= line)
            first = item + 1;
        else
            end = item;
    }
    constexpr size_t max_cells = 64;
    constexpr size_t max_bytes = 8192;
    if (!hick_editor_table_index_info(rich_index.get(), first, &table) ||
        line < table.first_line || line >= table.end_line || table.rows == 0 ||
        table.columns == 0 || table.columns > max_cells / table.rows ||
        (upgrade && (table.first_line != upgrade->start || table.end_line != upgrade->end)))
        return false;

    struct Cell {
        std::string text;
        std::optional<HickEditorRange> range;
    };
    std::vector<Cell> cells;
    size_t remaining = max_bytes;
    const bool editable = gtk_text_view_get_editable(view);
    for (size_t row = 0; row < table.rows; ++row) {
        for (size_t col = 0; col < table.columns; ++col) {
            size_t size;
            const auto *text = hick_editor_table_index_cell(rich_index.get(), first, row, col, &size);
            if (!text || size > remaining || std::memchr(text, '\0', size))
                return false;
            HickEditorRange range;
            const auto exact = editable &&
                hick_editor_table_index_cell_range(rich_index.get(), first, row, col, &range);
            cells.push_back({std::string(reinterpret_cast<const char *>(text), size),
                             exact ? std::optional{range} : std::nullopt});
            remaining -= size;
        }
    }
    auto *grid = GTK_GRID(gtk_grid_new());
    gtk_grid_set_column_spacing(grid, 12);
    gtk_grid_set_row_spacing(grid, 6);
    for (size_t index = 0; index < cells.size(); ++index) {
        const auto &cell = cells[index];
        GtkWidget *widget;
        if (cell.range) {
            widget = gtk_entry_new();
            gtk_editable_set_text(GTK_EDITABLE(widget), cell.text.c_str());
            gtk_editable_set_width_chars(GTK_EDITABLE(widget), 12);
            gtk_editable_set_max_width_chars(GTK_EDITABLE(widget), 24);
            g_object_set_data_full(G_OBJECT(widget), "hick-editor-table-cell",
                new HickEditorRange(*cell.range), +[](gpointer pointer) {
                    delete static_cast<HickEditorRange *>(pointer);
                });
            g_signal_connect(widget, "activate", G_CALLBACK(+[](GtkEntry *entry, gpointer) {
                auto *popover = gtk_widget_get_ancestor(GTK_WIDGET(entry), GTK_TYPE_POPOVER);
                auto *view = popover ? gtk_widget_get_parent(popover) : nullptr;
                auto *editor = view ? static_cast<Editor *>(g_object_get_data(G_OBJECT(view), owner_key)) : nullptr;
                if (!editor || editor->rich_popover != popover || !gtk_widget_get_mapped(popover))
                    return;
                const auto *revision = static_cast<HickEditorSnapshot *>(
                    g_object_get_data(G_OBJECT(popover), "hick-editor-preview-revision"));
                const auto *range = static_cast<HickEditorRange *>(
                    g_object_get_data(G_OBJECT(entry), "hick-editor-table-cell"));
                if (!range || !gtk_text_view_get_editable(editor->view) ||
                    !hick_editor_snapshot_matches(editor->snapshot.get(), revision))
                    return;
                std::string text(gtk_editable_get_text(GTK_EDITABLE(entry)));
                if (text.size() > max_bytes || !hick_editor_markdown_cell_is_literal(bytes(text), text.size())) {
                    gtk_widget_error_bell(view);
                    return;
                }
                if (read(revision, range->start, range->end) == text) {
                    editor->close_rich_preview();
                    return;
                }
                if (!editor->replace_range(revision, range->start, range->end, text))
                    gtk_widget_error_bell(view);
            }), nullptr);
        } else {
            auto *label = GTK_LABEL(gtk_label_new(cell.text.c_str()));
            gtk_label_set_selectable(label, TRUE);
            gtk_label_set_xalign(label, 0);
            gtk_label_set_max_width_chars(label, 24);
            gtk_label_set_ellipsize(label, PANGO_ELLIPSIZE_END);
            widget = GTK_WIDGET(label);
        }
        if (index < table.columns)
            gtk_widget_add_css_class(widget, "heading");
        gtk_grid_attach(grid, widget, index % table.columns, index / table.columns, 1, 1);
    }
    auto *scroll = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
    gtk_scrolled_window_set_max_content_width(scroll, 600);
    gtk_scrolled_window_set_max_content_height(scroll, 320);
    gtk_scrolled_window_set_propagate_natural_width(scroll, TRUE);
    gtk_scrolled_window_set_propagate_natural_height(scroll, TRUE);
    gtk_scrolled_window_set_child(scroll, GTK_WIDGET(grid));
    if (upgrade)
        gtk_popover_set_child(GTK_POPOVER(rich_popover), GTK_WIDGET(scroll));
    else
        open_preview(GTK_WIDGET(scroll), *anchor, false);
    if (rich_index_opening)
        opening_table_rows = HickEditorRange{table.first_line, table.end_line};
    else
        opening_table_rows.reset();
    return true;
}
bool Editor::set_equation_renderer(EquationRenderer renderer) {
    ++equation_renderer_version;
    equation_renderer = std::move(renderer);
    if (!equation_renderer && !tables_enabled) {
        release_rich();
    } else {
        if (preview_is_equation)
            close_rich_preview();
        schedule_rich();
    }
    return true;
}

bool Editor::show_equation_preview() {
    if (!equation_renderer || !rich_index || !rich_index_includes_math || !preview_anchor())
        return false;
    const auto caret = selection().caret;
    size_t line, size;
    bool inline_math;
    if (hick_editor_line_at(snapshot.get(), caret, &line) != HICK_EDITOR_OK)
        return false;
    const auto *formula = hick_editor_equation_at(rich_index.get(), line, caret, &size, &inline_math);
    if (!formula)
        return false;
    const std::string tex(reinterpret_cast<const char *>(formula), size);
    const auto revision = retain_source();
    const auto version = selection_version;
    const auto renderer_version = equation_renderer_version;
    const auto renderer = equation_renderer;
    const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep_alive(
        GTK_WIDGET(g_object_ref(root)), g_object_unref);
    auto *widget = renderer(tex, inline_math);
    if (!widget || gtk_widget_get_parent(widget))
        return false;
    if (g_object_is_floating(widget))
        g_object_ref_sink(widget);
    const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> content(widget, g_object_unref);
    const auto anchor = preview_anchor();
    if (!anchor || version != selection_version || renderer_version != equation_renderer_version ||
        !hick_editor_snapshot_matches(snapshot.get(), revision.get()))
        return false;
    open_preview(content.get(), *anchor, true);
    return true;
}
#else
bool Editor::enable_tables(bool) { return false; }
bool Editor::show_table_preview(std::optional<HickEditorRange>) { return false; }
bool Editor::set_equation_renderer(EquationRenderer) { return false; }
bool Editor::show_equation_preview() { return false; }
void Editor::close_rich_preview() {}
void Editor::release_rich() {}
void Editor::rich_changed() { cancel_obsolete_native_rows(); accessibility_changed(); retire_prose(); }
#endif
#ifdef HICK_EDITOR_GTK_MARKDOWN
GtkWidget *render_mathjax(const std::string &node, const std::string &helper,
                          std::string_view tex, bool inline_math) {
    struct Render {
        std::string node, helper, tex;
        bool inline_math;
        GWeakRef picture, message;
        guint deadline = 0;

        Render(const std::string &node, const std::string &helper, std::string_view tex,
               bool inline_math, GtkWidget *picture, GtkWidget *message)
            : node(node), helper(helper), tex(tex), inline_math(inline_math) {
            g_weak_ref_init(&this->picture, G_OBJECT(picture));
            g_weak_ref_init(&this->message, G_OBJECT(message));
        }

        ~Render() {
            g_weak_ref_clear(&picture);
            g_weak_ref_clear(&message);
        }
    };

    auto *contents = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    auto *picture = gtk_picture_new();
    gtk_picture_set_alternative_text(GTK_PICTURE(picture), std::string(tex).c_str());
    gtk_box_append(GTK_BOX(contents), picture);
    auto *message = gtk_label_new("Rendering equation…");
    gtk_box_append(GTK_BOX(contents), message);

    auto *cancel = g_cancellable_new();
    g_object_set_data_full(G_OBJECT(contents), "hick-editor-math-request", g_object_ref(cancel), +[](gpointer data) {
        g_cancellable_cancel(G_CANCELLABLE(data));
        g_object_unref(data);
    });
    g_signal_connect_data(contents, "unmap", G_CALLBACK(+[](GtkWidget *, gpointer data) {
        g_cancellable_cancel(G_CANCELLABLE(data));
    }), g_object_ref(cancel), +[](gpointer data, GClosure *) { g_object_unref(data); },
        static_cast<GConnectFlags>(0));

    auto *render = new Render(node, helper, tex, inline_math, picture, message);
    auto *task = g_task_new(nullptr, cancel, +[](GObject *, GAsyncResult *result, gpointer) {
        auto *task = G_TASK(result);
        auto &render = *static_cast<Render *>(g_task_get_task_data(task));
        if (render.deadline)
            g_source_remove(std::exchange(render.deadline, 0));
        const std::unique_ptr<GdkPixbuf, decltype(&g_object_unref)> image(
            static_cast<GdkPixbuf *>(g_task_propagate_pointer(task, nullptr)), g_object_unref);
        auto *picture = g_weak_ref_get(&render.picture);
        auto *message = g_weak_ref_get(&render.message);
        if (picture && message && image) {
            auto *texture = gdk_texture_new_for_pixbuf(image.get());
            gtk_picture_set_paintable(GTK_PICTURE(picture), GDK_PAINTABLE(texture));
            gtk_widget_set_visible(GTK_WIDGET(message), FALSE);
            g_object_unref(texture);
        } else if (message && gtk_widget_get_mapped(GTK_WIDGET(message))) {
            gtk_label_set_text(GTK_LABEL(message), "Equation preview unavailable");
        }
        if (picture)
            g_object_unref(picture);
        if (message)
            g_object_unref(message);
    }, nullptr);
    g_task_set_task_data(task, render, +[](gpointer data) { delete static_cast<Render *>(data); });
    render->deadline = g_timeout_add(5000, +[](gpointer data) -> gboolean {
        auto *task = G_TASK(data);
        static_cast<Render *>(g_task_get_task_data(task))->deadline = 0;
        g_cancellable_cancel(g_task_get_cancellable(task));
        return G_SOURCE_REMOVE;
    }, task);
    g_task_run_in_thread(task, +[](GTask *task, gpointer, gpointer data, GCancellable *cancel) {
        if (g_task_return_error_if_cancelled(task))
            return;
        const auto &render = *static_cast<Render *>(data);
        const auto flags = static_cast<GSubprocessFlags>(
            G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE);
        const std::unique_ptr<GSubprocess, decltype(&g_object_unref)> process(
            g_subprocess_new(flags, nullptr, render.node.c_str(), render.helper.c_str(),
                             render.inline_math ? "inline" : "display", nullptr), g_object_unref);
        GBytes *output = nullptr;
        if (process) {
            const std::unique_ptr<GBytes, decltype(&g_bytes_unref)> input(
                g_bytes_new_static(render.tex.data(), render.tex.size()), g_bytes_unref);
            if (!g_subprocess_communicate(process.get(), input.get(), cancel, &output, nullptr, nullptr)) {
                g_subprocess_force_exit(process.get());
            } else if (output && g_bytes_get_size(output) <= 512 * 1024 &&
                       g_subprocess_get_successful(process.get())) {
                const std::unique_ptr<GInputStream, decltype(&g_object_unref)> stream(
                    g_memory_input_stream_new_from_bytes(output), g_object_unref);
                const std::unique_ptr<GdkPixbuf, decltype(&g_object_unref)> svg(
                    gdk_pixbuf_new_from_stream(stream.get(), cancel, nullptr), g_object_unref);
                if (svg && gdk_pixbuf_get_width(svg.get()) <= 640 &&
                    gdk_pixbuf_get_height(svg.get()) <= 240) {
                    const auto width = gdk_pixbuf_get_width(svg.get());
                    const auto height = gdk_pixbuf_get_height(svg.get());
                    auto *image = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, width, height);
                    gdk_pixbuf_fill(image, 0xffffffff);
                    gdk_pixbuf_composite(svg.get(), image, 0, 0, width, height,
                                         0, 0, 1, 1, GDK_INTERP_NEAREST, 255);
                    g_bytes_unref(output);
                    g_task_return_pointer(task, image, g_object_unref);
                    return;
                }
            }
        }
        if (output)
            g_bytes_unref(output);
        g_task_return_pointer(task, nullptr, nullptr);
    });
    g_object_unref(task);
    g_object_unref(cancel);
    return contents;
}
#endif
#ifdef HICK_EDITOR_GTK_COLLABORATION
using Blob = std::unique_ptr<HickEditorBlob, decltype(&hick_editor_blob_close)>;

std::optional<std::vector<uint8_t>> replica_bytes(HickEditorBlob *raw) {
    const Blob blob(raw, hick_editor_blob_close);
    if (!blob)
        return std::nullopt;
    const auto length = hick_editor_blob_len(blob.get());
    const auto *data = hick_editor_blob_data(blob.get());
    if (!length)
        return std::vector<uint8_t>{};
    return std::vector<uint8_t>(data, data + length);
}

std::optional<RelativeSelection> Editor::relative_selection(const HickEditorSnapshot* base, Selection selected) const {
    // Keep a replacement's boundaries attached to surviving outer neighbors.
    // References into the deleted candidate/word need not survive Yrs Undo.
    const bool forward = selected.anchor <= selected.caret;
    auto anchor = replica_bytes(hick_editor_replica_anchor(replica.get(), base, selected.anchor,
        selected.anchor == selected.caret || !forward));
    auto caret = replica_bytes(hick_editor_replica_anchor(replica.get(), base, selected.caret, forward));
    if (!anchor || !caret) return std::nullopt;
    return RelativeSelection{std::move(*anchor), std::move(*caret)};
}

bool Editor::is_collaborative() const { return bool(replica); }
bool Editor::replica_idle() const {
    return replica && !draft && !installing && !grouping && !pending && !preediting;
}

bool Editor::history_confirmed(std::span<const uint8_t> update) const {
    return replica_idle() && hick_editor_replica_history_confirmed(replica.get(), update.data(), update.size());
}

std::optional<uint32_t> Editor::actor_id() const {
    return replica ? std::optional{replica_actor} : std::nullopt;
}

bool Editor::open_replica(uint32_t actor) {
    replica.reset(hick_editor_replica_open_with_history(actor));
    if (!replica)
        return false;
    replica_actor = actor;
    snapshot = retain_source();
    return bool(snapshot);
}

bool Editor::on_local_update(LocalReplicaUpdate callback) {
    if (!replica)
        return false;
    local_update = std::move(callback);
    if (!local_update)
        release_updates();
    return true;
}

void Editor::release_updates() {
    if (update_idle)
        g_source_remove(std::exchange(update_idle, 0));
    pending_updates.clear();
}

void Editor::queue_local_update(const HickEditorBlob *blob) {
    const auto length = hick_editor_blob_len(blob);
    if (!local_update || !length)
        return;
    const auto *data = hick_editor_blob_data(blob);
    pending_updates.emplace_back(data, data + length);
    if (update_idle)
        return;
    update_idle = g_idle_add(+[](gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep_alive(
            GTK_WIDGET(g_object_ref(editor.root)), g_object_unref);
        editor.update_idle = 0;
        auto packets = std::exchange(editor.pending_updates, {});
        for (auto &packet : packets) {
            auto send = editor.local_update;
            if (!send)
                break;
            send(std::move(packet));
        }
        return G_SOURCE_REMOVE;
    }, this);
}

std::optional<std::vector<uint8_t>> Editor::state_vector() const {
    return replica && !draft ? replica_bytes(hick_editor_replica_vector(replica.get())) : std::nullopt;
}

std::optional<std::vector<uint8_t>> Editor::update_since(std::span<const uint8_t> vector) const {
    return replica && !draft
        ? replica_bytes(hick_editor_replica_diff(replica.get(), vector.data(), vector.size())) : std::nullopt;
}

ReplicaUpdate Editor::apply_update(std::span<const uint8_t> update) {
    if (!replica)
        return ReplicaUpdate::Refused;
    if (installing || grouping || pending || draft || preediting)
        return ReplicaUpdate::Busy;
    return update_replica([&] {
        const auto result = hick_editor_replica_apply(replica.get(), update.data(), update.size());
        if (result < 0)
            return ReplicaUpdate::Refused;
        return result == 0 ? ReplicaUpdate::Unchanged : ReplicaUpdate::Applied;
    });
}

ReplicaUpdate Editor::update_replica(const std::function<ReplicaUpdate()> &change) {
    const auto previous = selection();
    const bool selected_all = whole_selection;
    const auto [reading, position] = reading_position();
    const auto make_anchor = [&](size_t offset, bool right) {
        return Blob(hick_editor_replica_anchor(replica.get(), snapshot.get(), offset, right), hick_editor_blob_close);
    };
    const bool forward = previous.anchor <= previous.caret;
    const auto anchor = make_anchor(previous.anchor, forward);
    const auto caret = make_anchor(previous.caret, previous.anchor == previous.caret || !forward);
    const auto view_anchor = make_anchor(reading, true);
    const auto result = change();
    if (result != ReplicaUpdate::Applied) {
        if (result == ReplicaUpdate::Unchanged) {
            refresh_peer_carets();
            refresh_peer_highlights();
        }
        return result;
    }
    snapshot = retain_source();
    refresh_peer_carets();
    rich_changed();
    const auto length = hick_editor_utf16_length(snapshot.get());
    const auto resolve = [&](const Blob &mark, size_t fallback) {
        size_t offset = fallback;
        if (mark)
            hick_editor_replica_resolve(replica.get(), hick_editor_blob_data(mark.get()),
                                       hick_editor_blob_len(mark.get()), &offset);
        offset = std::min(offset, length);
        size_t ignored;
        if (offset > 0 && offset < length &&
            (hick_editor_line_at(snapshot.get(), offset, &ignored) != HICK_EDITOR_OK ||
             read(snapshot.get(), offset - 1, offset + 1) == "\r\n"))
            ++offset;
        return offset;
    };
    const Selection retained{resolve(anchor, previous.anchor), resolve(caret, previous.caret)};
    size_t row = 0;
    const auto visible = resolve(view_anchor, reading);
    hick_editor_line_at(snapshot.get(), visible, &row);
    auto relocated = position;
    if (relocated.source_column) relocated.source_column = visible;
    if (!show(row, visible, std::nullopt, selected_all, relocated, retained))
        show(0);
    update_history_actions();
    return result;
}

bool Editor::can_replay_replica(bool backward) const {
    return replica && !draft && !preediting && hick_editor_replica_can_replay_history(replica.get(), backward);
}

void Editor::replay_replica(bool backward) {
    if (!can_replay_replica(backward))
        return;
    const auto result = update_replica([&] {
        const Blob update(hick_editor_replica_replay_history(replica.get(), backward), hick_editor_blob_close);
        if (!update)
            return ReplicaUpdate::Refused;
        queue_local_update(update.get());
        return hick_editor_blob_len(update.get()) ? ReplicaUpdate::Applied : ReplicaUpdate::Unchanged;
    });
    if (result == ReplicaUpdate::Applied) {
        const auto found = composition_selections.find(hick_editor_replica_replayed_history_token(replica.get()));
        if (found != composition_selections.end()) {
            const auto& saved = backward ? found->second.before : found->second.after;
            size_t anchor, caret, row;
            if (hick_editor_replica_resolve(replica.get(), saved.anchor.data(), saved.anchor.size(), &anchor) == HICK_EDITOR_OK
                && hick_editor_replica_resolve(replica.get(), saved.caret.data(), saved.caret.size(), &caret) == HICK_EDITOR_OK
                && hick_editor_line_at(snapshot.get(), caret, &row) == HICK_EDITOR_OK)
                show(row, caret, anchor);
            schedule_presence();
        }
    }
}

void Editor::finish_replica_action(const Checkpoint &before, bool failed) {
    const auto staged = std::exchange(draft, std::nullopt);
    if (!staged) {
        refresh_peer_highlights();
        return;
    }
    bool committed = false;
    if (!failed) {
        const auto replacement = read(snapshot.get(), staged->first, staged->new_end);
        if (replacement)
            committed = replace_source(before.source.get(), staged->first, staged->old_end, *replacement);
    }
    if (!committed) {
        snapshot = retain_source();
        if (!show_checkpoint(before))
            show(0);
    }
    if (committed)
        refresh_peer_highlights();
    rich_changed();
    update_history_actions();
}
#else
bool Editor::is_collaborative() const { return false; }
bool Editor::replica_idle() const { return false; }
bool Editor::history_confirmed(std::span<const uint8_t>) const { return false; }
std::optional<uint32_t> Editor::actor_id() const { return std::nullopt; }
bool Editor::open_replica(uint32_t) { return false; }
bool Editor::on_local_update(LocalReplicaUpdate) { return false; }
void Editor::release_updates() {}
std::optional<std::vector<uint8_t>> Editor::state_vector() const { return std::nullopt; }
std::optional<std::vector<uint8_t>> Editor::update_since(std::span<const uint8_t>) const { return std::nullopt; }
ReplicaUpdate Editor::apply_update(std::span<const uint8_t>) { return ReplicaUpdate::Refused; }
void Editor::finish_replica_action(const Checkpoint &, bool) {}
bool Editor::can_replay_replica(bool) const { return false; }
void Editor::replay_replica(bool) {}
#endif

Snapshot Editor::retain_source() const {
    if (plain_draft)
        // An empty preview retains the exact immutable draft revision.
        return {hick_editor_preview_replace(snapshot.get(), 0, 0, nullptr, 0), hick_editor_release};
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (replica && !draft)
        return {hick_editor_replica_snapshot(replica.get()), hick_editor_release};
#endif
    return {hick_editor_snapshot(source.get()), hick_editor_release};
}

const HickEditorSnapshot *Editor::published_snapshot() const {
    if (plain_draft && pending) return pending->source.get();
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (draft && pending)
        return pending->source.get();
#endif
    return snapshot.get();
}

bool Editor::replace_source(const HickEditorSnapshot *base, size_t first, size_t last, std::string_view text) {
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (replica) {
        const Blob update(hick_editor_replica_replace(replica.get(), base, first, last, bytes(text), text.size()),
                          hick_editor_blob_close);
        if (!update)
            return false;
        snapshot = retain_source();
        queue_local_update(update.get());
        refresh_peer_carets();
        schedule_presence();
        return true;
    }
#endif
    if (hick_editor_replace(source.get(), base, first, last, bytes(text), text.size()) != HICK_EDITOR_OK)
        return false;
    snapshot = retain_source();
    return true;
}

bool Editor::stage_native_edit(size_t first, size_t last, std::string_view text, size_t inserted_units) {
#ifdef HICK_EDITOR_GTK_COLLABORATION
    if (replica) {
        if (draft && (first > draft->new_end || last < draft->first))
            return false;
        if (!draft) {
            const Snapshot base(hick_editor_snapshot(source.get()), hick_editor_release);
            if (hick_editor_restore(source.get(), base.get(), snapshot.get()) != HICK_EDITOR_OK)
                return false;
        }
        const Snapshot base(hick_editor_snapshot(source.get()), hick_editor_release);
        if (hick_editor_replace(source.get(), base.get(), first, last, bytes(text), text.size()) != HICK_EDITOR_OK)
            return false;
        if (draft) {
            const auto new_end = std::max(draft->new_end, last);
            draft->first = std::min(draft->first, first);
            draft->old_end += new_end - draft->new_end;
            draft->new_end = new_end - (last - first) + inserted_units;
        } else {
            draft = Draft{first, last, first + inserted_units};
        }
        snapshot = retain_source();
        return true;
    }
#endif
    if (!grouping) return replace_source(snapshot.get(), first, last, text);
    Snapshot next(hick_editor_preview_replace(snapshot.get(), first, last, bytes(text), text.size()), hick_editor_release);
    if (!next) return false;
    if (plain_draft) {
        const auto through = std::max(plain_draft->new_end, last);
        plain_draft->first = std::min(plain_draft->first, first);
        plain_draft->old_end += through - plain_draft->new_end;
        plain_draft->new_end = through - (last - first) + inserted_units;
    } else plain_draft = Draft{first, last, first + inserted_units};
    snapshot = std::move(next);
    return true;
}
#ifdef HICK_EDITOR_GTK_COLLABORATION
bool Editor::on_local_caret(LocalReplicaUpdate callback) {
    if (!replica)
        return false;
    sent_caret.clear();
    local_caret = std::move(callback);
    schedule_presence();
    return true;
}

bool Editor::on_local_selection(LocalSelectionUpdate callback) {
    if (!replica)
        return false;
    sent_selection.reset();
    local_selection = std::move(callback);
    schedule_presence();
    return true;
}

void Editor::release_presence() {
    if (presence_idle)
        g_source_remove(std::exchange(presence_idle, 0));
    sent_caret.clear();
    sent_selection.reset();
}

void Editor::schedule_presence() {
    if ((!local_caret && !local_selection) || presence_idle || grouping || draft)
        return;
    presence_idle = g_idle_add(+[](gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        const std::unique_ptr<GtkWidget, decltype(&g_object_unref)> keep_alive(
            GTK_WIDGET(g_object_ref(editor.root)), g_object_unref);
        editor.presence_idle = 0;
        if ((!editor.local_caret && !editor.local_selection) || editor.grouping || editor.draft)
            return G_SOURCE_REMOVE;
        const auto selected = editor.whole_selection
            ? Selection{hick_editor_utf16_length(editor.snapshot.get()), 0} : editor.selection();
        const auto relative = [&](size_t offset, bool right) {
            return replica_bytes(hick_editor_replica_anchor(editor.replica.get(), editor.snapshot.get(), offset, right));
        };
        const auto caret = relative(selected.caret, true);
        if (!caret)
            return G_SOURCE_REMOVE;
        auto publish_caret = editor.local_caret;
        const auto version = editor.selection_version;
        const auto revision = editor.retain_source();
        std::optional<RelativeSelection> range;
        if (editor.local_selection) {
            if (selected.anchor == selected.caret) {
                range = RelativeSelection{*caret, *caret};
            } else {
                const bool forward = selected.anchor < selected.caret;
                auto anchor = relative(selected.anchor, forward);
                auto focus = relative(selected.caret, !forward);
                if (anchor && focus)
                    range = RelativeSelection{std::move(*anchor), std::move(*focus)};
            }
        }
        if (publish_caret && *caret != editor.sent_caret) {
            editor.sent_caret = *caret;
            publish_caret(*caret);
        }
        if (range && range != editor.sent_selection && editor.local_selection &&
            version == editor.selection_version && hick_editor_snapshot_matches(revision.get(), editor.snapshot.get())) {
            editor.sent_selection = range;
            auto publish = editor.local_selection;
            publish(std::move(*range));
        }
        return G_SOURCE_REMOVE;
    }, this);
}

bool Editor::set_peer_caret(uint32_t actor, std::span<const uint8_t> anchor, GdkRGBA color) {
    if (anchor.size() > 1024)
        return false;
    return set_peer_selection(actor, {{}, {anchor.begin(), anchor.end()}}, color);
}

bool Editor::set_peer_selection(uint32_t actor, const RelativeSelection &position, GdkRGBA color) {
    if (!replica || actor == replica_actor)
        return false;
    if (position.caret.empty()) {
        const auto peer = peers.find(actor);
        if (peer != peers.end()) {
            if (peer->second.highlight)
                gtk_text_tag_table_remove(gtk_text_buffer_get_tag_table(buffer), peer->second.highlight);
            peers.erase(peer);
            gtk_widget_queue_draw(GTK_WIDGET(view));
        }
        return true;
    }
    const auto channel = [](float value) { return std::isfinite(value) && value >= 0 && value <= 1; };
    if (position.caret.size() > 1024 || position.anchor.size() > 1024 ||
        (!peers.contains(actor) && peers.size() >= 128) ||
        !channel(color.red) || !channel(color.green) || !channel(color.blue) || !channel(color.alpha))
        return false;
    auto &peer = peers[actor];
    peer.position = position;
    peer.color = color;
    resolve_peer_caret(peer);
    if (!installing && !grouping && !draft)
        refresh_peer_highlight(peer);
    gtk_widget_queue_draw(GTK_WIDGET(view));
    return true;
}

std::optional<size_t> Editor::peer_caret(uint32_t actor) const {
    const auto peer = peers.find(actor);
    return peer == peers.end() ? std::nullopt : peer->second.caret;
}

std::optional<Selection> Editor::peer_selection(uint32_t actor) const {
    const auto peer = peers.find(actor);
    if (peer == peers.end() || !peer->second.anchor || !peer->second.caret)
        return std::nullopt;
    return Selection{*peer->second.anchor, *peer->second.caret};
}

void Editor::resolve_peer_caret(PeerCaret &peer) const {
    const auto resolve = [&](const std::vector<uint8_t> &mark) -> std::optional<size_t> {
        size_t offset;
        if (!mark.empty() &&
            hick_editor_replica_resolve(replica.get(), mark.data(), mark.size(), &offset) == HICK_EDITOR_OK)
            return offset;
        return std::nullopt;
    };
    peer.caret = resolve(peer.position.caret);
    peer.anchor = resolve(peer.position.anchor);
}

void Editor::refresh_peer_highlight(PeerCaret &peer) {
    GtkTextIter start, end;
    if (peer.highlight) {
        gtk_text_buffer_get_bounds(buffer, &start, &end);
        gtk_text_buffer_remove_tag(buffer, peer.highlight, &start, &end);
    }
    if (!peer.caret || !peer.anchor || *peer.caret == *peer.anchor || boundaries.empty())
        return;
    const auto low = std::max(boundaries.front(), std::min(*peer.anchor, *peer.caret));
    const auto high = std::min(boundaries.back(), std::max(*peer.anchor, *peer.caret));
    if (low >= high)
        return;
    const auto first = canonical_native_boundary(boundaries, native_context_prefix, low);
    const auto last = std::lower_bound(first, boundaries.end(), high);
    if (first == last)
        return;
    auto tint = peer.color;
    tint.alpha *= 0.25;
    if (!peer.highlight)
        peer.highlight = gtk_text_buffer_create_tag(buffer, nullptr, "background-rgba", &tint, nullptr);
    else
        g_object_set(peer.highlight, "background-rgba", &tint, nullptr);
    gtk_text_buffer_get_iter_at_offset(buffer, &start, static_cast<int>(first - boundaries.begin()));
    gtk_text_buffer_get_iter_at_offset(buffer, &end, static_cast<int>(last - boundaries.begin()));
    gtk_text_buffer_apply_tag(buffer, peer.highlight, &start, &end);
}

void Editor::refresh_peer_highlights() {
    for (auto &entry : peers)
        refresh_peer_highlight(entry.second);
}

void Editor::refresh_peer_carets() {
    if (peers.empty())
        return;
    for (auto &entry : peers)
        resolve_peer_caret(entry.second);
    gtk_widget_queue_draw(GTK_WIDGET(view));
}

void Editor::snapshot_peer_carets(GtkSnapshot *layer) {
    if (peers.empty() || installing || draft || boundaries.empty())
        return;
    GdkRectangle visible;
    gtk_text_view_get_visible_rect(view, &visible);
    for (const auto &[actor, peer] : peers) {
        if (!peer.caret || *peer.caret < boundaries.front() || *peer.caret > boundaries.back())
            continue;
        const auto found = canonical_native_boundary(boundaries, native_context_prefix, *peer.caret);
        if (found == boundaries.end())
            continue;
        GtkTextIter iter;
        gtk_text_buffer_get_iter_at_offset(buffer, &iter, static_cast<int>(found - boundaries.begin()));
        GdkRectangle cursor;
        gtk_text_view_get_cursor_locations(view, &iter, &cursor, nullptr);
        cursor.width = 3;
        GdkRectangle clipped;
        if (!gdk_rectangle_intersect(&visible, &cursor, &clipped))
            continue;
        graphene_rect_t rectangle;
        graphene_rect_init(&rectangle, clipped.x, clipped.y, clipped.width, clipped.height);
        gtk_snapshot_append_color(layer, &peer.color, &rectangle);
    }
}
#else
bool Editor::on_local_caret(LocalReplicaUpdate) { return false; }
bool Editor::on_local_selection(LocalSelectionUpdate) { return false; }
bool Editor::set_peer_selection(uint32_t, const RelativeSelection &, GdkRGBA) { return false; }
std::optional<SourceSelection> Editor::peer_selection(uint32_t) const { return std::nullopt; }
bool Editor::set_peer_caret(uint32_t, std::span<const uint8_t>, GdkRGBA) { return false; }
std::optional<size_t> Editor::peer_caret(uint32_t) const { return std::nullopt; }
void Editor::release_presence() {}
void Editor::schedule_presence() {}
void Editor::refresh_peer_highlights() {}
#endif
void Editor::mount_find(GtkOverlay *overlay) {
    find_panel = gtk_frame_new(nullptr);
    gtk_widget_set_name(find_panel, "source-find-panel");
    gtk_widget_add_css_class(find_panel, "background");
    gtk_widget_set_halign(find_panel, GTK_ALIGN_END);
    gtk_widget_set_valign(find_panel, GTK_ALIGN_START);
    gtk_widget_set_margin_top(find_panel, 6);
    gtk_widget_set_margin_end(find_panel, 6);
    auto *layout = GTK_GRID(gtk_grid_new());
    gtk_grid_set_row_spacing(layout, 4);
    gtk_grid_set_column_spacing(layout, 4);
    gtk_widget_set_margin_top(GTK_WIDGET(layout), 6);
    gtk_widget_set_margin_bottom(GTK_WIDGET(layout), 6);
    gtk_widget_set_margin_start(GTK_WIDGET(layout), 6);
    gtk_widget_set_margin_end(GTK_WIDGET(layout), 6);
    gtk_frame_set_child(GTK_FRAME(find_panel), GTK_WIDGET(layout));
    const auto entry = [layout](const char *name, const char *label, int row) {
        auto *field = GTK_ENTRY(gtk_entry_new());
        gtk_widget_set_name(GTK_WIDGET(field), name);
        gtk_entry_set_max_length(field, 1024);
        gtk_editable_set_width_chars(GTK_EDITABLE(field), 16);
        gtk_entry_set_placeholder_text(field, label);
        gtk_accessible_update_property(GTK_ACCESSIBLE(field), GTK_ACCESSIBLE_PROPERTY_LABEL, label, -1);
        gtk_grid_attach(layout, GTK_WIDGET(field), 0, row, 1, 1);
        return field;
    };
    find_query = entry("source-find-query", "Find", 0);
    find_replacement = entry("source-find-replacement", "Replace with", 1);
    const auto button = [layout](const char *label, int column, int row) {
        auto *widget = gtk_button_new_with_label(label);
        gtk_grid_attach(layout, widget, column, row, 1, 1);
        return widget;
    };
    auto *previous = button("Previous", 1, 0);
    auto *next = button("Next", 2, 0);
    auto *close = button("×", 3, 0);
    gtk_accessible_update_property(GTK_ACCESSIBLE(close), GTK_ACCESSIBLE_PROPERTY_LABEL, "Close Find", -1);
    find_case = GTK_CHECK_BUTTON(gtk_check_button_new_with_label("Match case"));
    gtk_widget_set_name(GTK_WIDGET(find_case), "source-find-case");
    gtk_grid_attach(layout, GTK_WIDGET(find_case), 1, 1, 1, 1);
    find_replace = button("Replace", 2, 1);
    find_replace_all = button("Replace all", 3, 1);
    find_status = GTK_LABEL(gtk_label_new(nullptr));
    gtk_widget_set_name(GTK_WIDGET(find_status), "source-find-status");
    gtk_label_set_xalign(find_status, 0);
    gtk_label_set_wrap(find_status, TRUE);
    gtk_grid_attach(layout, GTK_WIDGET(find_status), 0, 2, 4, 1);
    gtk_overlay_add_overlay(overlay, find_panel);
    gtk_overlay_set_measure_overlay(overlay, find_panel, FALSE);
    gtk_widget_set_visible(find_panel, FALSE);

    const auto cancel = +[](GtkWidget *, gpointer data) { static_cast<Editor *>(data)->stop_find(); };
    g_signal_connect(find_query, "changed", G_CALLBACK(cancel), this);
    g_signal_connect(find_case, "toggled", G_CALLBACK(cancel), this);
    g_signal_connect(find_replacement, "changed", G_CALLBACK(+[](GtkEditable *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (editor.find_job)
            editor.stop_find();
    }), this);
    const auto forward = +[](GtkWidget *, gpointer data) { static_cast<Editor *>(data)->run_find(FindMode::Next); };
    g_signal_connect(find_query, "activate", G_CALLBACK(forward), this);
    g_signal_connect(next, "clicked", G_CALLBACK(forward), this);
    g_signal_connect(previous, "clicked", G_CALLBACK(+[](GtkButton *, gpointer data) {
        static_cast<Editor *>(data)->run_find(FindMode::Previous);
    }), this);
    g_signal_connect(find_replace, "clicked", G_CALLBACK(+[](GtkButton *, gpointer data) {
        static_cast<Editor *>(data)->replace_current_match();
    }), this);
    g_signal_connect(find_replace_all, "clicked", G_CALLBACK(+[](GtkButton *, gpointer data) {
        static_cast<Editor *>(data)->run_find(FindMode::ReplaceAll);
    }), this);
    g_signal_connect(close, "clicked", G_CALLBACK(+[](GtkButton *, gpointer data) {
        static_cast<Editor *>(data)->close_find();
    }), this);

    auto *keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
    g_signal_connect(keys, "key-pressed", G_CALLBACK(+[](GtkEventControllerKey *, guint key,
        guint, GdkModifierType modifiers, gpointer data) -> gboolean {
        auto &editor = *static_cast<Editor *>(data);
        if (editor.preediting)
            return FALSE;
        const auto state = modifiers & (GDK_CONTROL_MASK | GDK_META_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK);
        const auto primary = state & (GDK_CONTROL_MASK | GDK_META_MASK);
        const auto shift = state & GDK_SHIFT_MASK;
        const auto visible = gtk_widget_get_visible(editor.find_panel);
        if (primary && !shift && !(state & GDK_ALT_MASK) && key == GDK_KEY_f) {
            editor.open_find();
        } else if (visible && state == 0 && key == GDK_KEY_Escape) {
            editor.close_find();
        } else if (!(state & GDK_ALT_MASK) && ((primary && gdk_keyval_to_lower(key) == GDK_KEY_g) ||
                   (!primary && key == GDK_KEY_F3))) {
            if (!visible)
                editor.open_find();
            editor.run_find(shift ? FindMode::Previous : FindMode::Next);
        } else if (visible && state == GDK_SHIFT_MASK && (key == GDK_KEY_Return || key == GDK_KEY_KP_Enter)) {
            auto *root = gtk_widget_get_root(GTK_WIDGET(editor.find_query));
            auto *focus = root ? gtk_root_get_focus(root) : nullptr;
            if (!focus || (focus != GTK_WIDGET(editor.find_query) &&
                !gtk_widget_is_ancestor(focus, GTK_WIDGET(editor.find_query))))
                return FALSE;
            editor.run_find(FindMode::Previous);
        } else {
            return FALSE;
        }
        return TRUE;
    }), this);
    gtk_widget_add_controller(root, keys);
    update_find_actions();
}

void Editor::mount(GtkWidget *root) {
    this->root = root;
    scroller = gtk_scrolled_window_new();
    gtk_widget_set_hexpand(scroller, TRUE);
    gtk_widget_set_vexpand(scroller, TRUE);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_AUTOMATIC,
                                   GTK_POLICY_EXTERNAL);
    view = GTK_TEXT_VIEW(g_object_new(history_text_view_get_type(), nullptr));
    attach_ime();
    g_object_set_data(G_OBJECT(view), owner_key, this);
    g_object_ref_sink(view);
    gtk_text_view_set_monospace(view, TRUE);
    gtk_text_view_set_wrap_mode(view, GTK_WRAP_NONE);
    buffer = gtk_text_view_get_buffer(view);
#if GTK_CHECK_VERSION(4, 22, 0)
    // GtkTextView's content notifications use mounted-window offsets. Publish
    // source-coordinate changes after the guarded background diff instead.
    for (const char *signal : {"insert-text", "delete-range"}) {
        const auto id = g_signal_lookup(signal, GTK_TYPE_TEXT_BUFFER);
        g_signal_handlers_block_matched(buffer,
            GSignalMatchType(G_SIGNAL_MATCH_ID | G_SIGNAL_MATCH_DATA), id, 0, nullptr, nullptr, view);
    }
#endif

    g_object_ref(buffer);
    GtkTextIter start;
    gtk_text_buffer_get_start_iter(buffer, &start);
    reveal_mark = gtk_text_buffer_create_mark(buffer, nullptr, &start, TRUE);
    gtk_text_buffer_set_enable_undo(buffer, FALSE);
    update_history_actions();
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), GTK_WIDGET(view));
    vertical = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scroller));
    g_object_ref(vertical);
    native_horizontal = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(scroller));
    g_object_ref(native_horizontal);
    g_signal_connect_after(native_horizontal, "value-changed", G_CALLBACK(+[](GtkAdjustment *adjustment, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        editor.remember_pointer_reading();
        const auto value = gtk_adjustment_get_value(adjustment);
        const auto before = std::exchange(editor.previous_horizontal, value);
        if (!editor.installing && !editor.positioning) {
            if (editor.horizontal_reference) editor.horizontal_travel += value - before;
            editor.schedule_scroll();
        }
    }), this);

    rows = gtk_adjustment_new(0, 0, 1, 1, 24, 0);
    auto *overlay = GTK_OVERLAY(gtk_overlay_new());
    gtk_overlay_set_child(overlay, scroller);
    auto *body = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_vexpand(body, TRUE);
    gtk_box_append(GTK_BOX(body), GTK_WIDGET(overlay));
    gtk_box_append(GTK_BOX(body), gtk_scrollbar_new(GTK_ORIENTATION_VERTICAL, rows));
    gtk_box_append(GTK_BOX(root), body);
    columns = gtk_adjustment_new(0, 0, 0, 1, 1, 0);
    horizontal_bar = gtk_scrollbar_new(GTK_ORIENTATION_HORIZONTAL, columns);
    gtk_accessible_update_property(GTK_ACCESSIBLE(horizontal_bar), GTK_ACCESSIBLE_PROPERTY_LABEL, "Horizontal source position", -1);
    gtk_widget_set_visible(horizontal_bar, FALSE);
    gtk_box_append(GTK_BOX(root), horizontal_bar);
    g_object_ref(columns);
    g_signal_connect(columns, "value-changed", G_CALLBACK(+[](GtkAdjustment *adjustment, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing) {
            editor.horizontal_reference.reset();
            if (gtk_adjustment_get_value(adjustment) == 0) {
                editor.remember_horizontal_head();
            }
            editor.pan_horizontal(size_t(gtk_adjustment_get_value(adjustment)));
        }
    }), this);
    g_object_ref(rows);
    mount_find(overlay);

    g_signal_connect_after(vertical, "changed", G_CALLBACK(+[](GtkAdjustment *, gpointer data) {
        static_cast<Editor *>(data)->restore_pointer_extent();
    }), this);
    g_signal_connect_after(vertical, "value-changed", G_CALLBACK(+[](GtkAdjustment *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        editor.remember_pointer_reading();
        if (!editor.installing) {
            editor.close_rich_preview();
            editor.schedule_scroll();
        }
    }), this);
    auto *clicks = gtk_event_controller_legacy_new();
    gtk_event_controller_set_propagation_phase(clicks, GTK_PHASE_CAPTURE);
    g_signal_connect(clicks, "event", G_CALLBACK(+[](GtkEventControllerLegacy *controller, GdkEvent *event,
                                                     gpointer) -> gboolean {
        auto *widget = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(controller));
        auto *editor = widget ? static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key)) : nullptr;
        if (editor) {
            const auto type = gdk_event_get_event_type(event);
            const bool primary = (type == GDK_BUTTON_PRESS || type == GDK_BUTTON_RELEASE)
                && gdk_button_event_get_button(event) == GDK_BUTTON_PRIMARY;
            if (primary && type == GDK_BUTTON_PRESS) {
                editor->clear_pointer_reading();
                editor->primary_selecting = true;
            }
            if (!editor->installing && editor->primary_selecting && (type == GDK_MOTION_NOTIFY
                || type == GDK_BUTTON_PRESS || type == GDK_BUTTON_RELEASE || type == GDK_KEY_PRESS || type == GDK_SCROLL))
                editor->before_pointer_input();
            if ((primary && type == GDK_BUTTON_RELEASE) || type == GDK_GRAB_BROKEN
                || (type == GDK_FOCUS_CHANGE && !gdk_focus_event_get_in(event))) {
                editor->primary_selecting = false;
                editor->clear_pointer_reading();
            }
            if (type == GDK_BUTTON_PRESS || type == GDK_SCROLL || type == GDK_KEY_PRESS || type == GDK_TOUCH_BEGIN)
                editor->cancel_prose_scroll();
        }
        if (editor && editor->parked && gdk_event_get_event_type(event) == GDK_BUTTON_PRESS &&
            gdk_button_event_get_button(event) == GDK_BUTTON_PRIMARY) {
            editor->parked.reset();
            ++editor->selection_version;
        }
        return FALSE;
    }), nullptr);
    gtk_widget_add_controller(GTK_WIDGET(view), clicks);
    g_signal_connect(view, "move-cursor", G_CALLBACK(+[](GtkTextView *view, GtkMovementStep step, int count, gboolean extend, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        editor.cancel_prose_scroll();
        if (step != GTK_MOVEMENT_BUFFER_ENDS || count == 0) return;
        // GTK only knows the mounted slice. Resolve document ends in source units,
        // retaining an offscreen Shift anchor through show()'s guarded projection.
        g_signal_stop_emission_by_name(view, "move-cursor");
        if (editor.installing || editor.preediting || editor.ime_checkpoint || editor.grouping || editor.pending) return;
        const auto length = hick_editor_utf16_length(editor.snapshot.get());
        const auto target = count < 0 ? size_t(0) : length;
        const auto anchor = extend ? (editor.whole_selection ? length : editor.selection().anchor) : target;
        size_t row = 0;
        if (hick_editor_line_at(editor.snapshot.get(), target, &row) != HICK_EDITOR_OK || !editor.show(row, target, anchor))
            gtk_widget_error_bell(GTK_WIDGET(view));
    }), this);
    g_signal_connect(view, "move-viewport", G_CALLBACK(+[](GtkTextView *, GtkScrollStep, int, gpointer data) {
        static_cast<Editor *>(data)->cancel_prose_scroll();
    }), this);

    const auto refresh_actions = +[](GObject *, GParamSpec *, gpointer data) {
        static_cast<Editor *>(data)->update_history_actions();
    };
    g_signal_connect_after(buffer, "notify", G_CALLBACK(refresh_actions), this);
    g_signal_connect_after(view, "notify", G_CALLBACK(+[](GObject *, GParamSpec *property, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (editor.prose_wrap && (g_str_equal(property->name, "left-margin")
            || g_str_equal(property->name, "right-margin") || g_str_equal(property->name, "tabs"))) {
            editor.remember_reading_position();
            editor.wrap_dirty = true;
            editor.schedule_scroll();
        }
    }), this);
    g_signal_connect_after(view, "notify::editable", G_CALLBACK(+[](GObject *, GParamSpec *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        editor.update_history_actions();
        editor.close_rich_preview();
    }), this);
    g_signal_connect(view, "select-all", G_CALLBACK(+[](GtkTextView *widget, gboolean select, gpointer data) {
        if (select) {
            static_cast<Editor *>(data)->select_all();
            g_signal_stop_emission_by_name(widget, "select-all");
        }
    }), this);
    g_signal_connect(buffer, "mark-set", G_CALLBACK(+[](GtkTextBuffer *native, const GtkTextIter *,
                                                         GtkTextMark *mark, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing && !editor.ime_checkpoint &&
            (mark == gtk_text_buffer_get_insert(native) || mark == gtk_text_buffer_get_selection_bound(native))) {
            if (editor.native_context_prefix) {
                GtkTextIter actual; gtk_text_buffer_get_iter_at_mark(native, &actual, mark);
                if (gtk_text_iter_get_offset(&actual) < int(editor.native_context_prefix)) {
                    gtk_text_buffer_get_iter_at_offset(native, &actual, int(editor.native_context_prefix));
                    const bool guarded = std::exchange(editor.installing, true);
                    gtk_text_buffer_move_mark(native, mark, &actual); editor.installing = guarded;
                }
            }
            ++editor.selection_version;
            if (editor.primary_selecting && editor.parked) {
                GtkTextIter caret; GtkTextIter clipped;
                gtk_text_buffer_get_iter_at_mark(native, &caret, gtk_text_buffer_get_insert(native));
                editor.parked->caret = editor.boundaries.at(gtk_text_iter_get_offset(&caret));
                const auto anchor = canonical_native_boundary(editor.boundaries, editor.native_context_prefix, editor.parked->anchor);
                gtk_text_buffer_get_iter_at_offset(native, &clipped,
                    int(std::min(anchor, editor.boundaries.end() - 1) - editor.boundaries.begin()));
                const bool guarded = std::exchange(editor.installing, true);
                gtk_text_buffer_move_mark(native, gtk_text_buffer_get_selection_bound(native), &clipped);
                editor.installing = guarded;
            } else {
                editor.parked.reset();
            }
            editor.close_rich_preview();
            if (editor.whole_selection) {
                GtkTextIter bound; GtkTextIter insert;
                gtk_text_buffer_get_iter_at_mark(native, &bound, gtk_text_buffer_get_selection_bound(native));
                gtk_text_buffer_get_iter_at_mark(native, &insert, gtk_text_buffer_get_insert(native));
                editor.whole_selection = editor.boundaries.at(gtk_text_iter_get_offset(&bound)) == editor.boundaries.back()
                    && editor.boundaries.at(gtk_text_iter_get_offset(&insert)) == editor.boundaries.front();
            }
            editor.schedule_primary();
            editor.schedule_presence();
            editor.update_find_actions();
        }
    }), this);
    g_signal_connect(view, "copy-clipboard", G_CALLBACK(+[](GtkTextView *widget, gpointer data) {
        g_signal_stop_emission_by_name(widget, "copy-clipboard");
        static_cast<Editor *>(data)->clipboard(false);
    }), this);
    g_signal_connect(view, "cut-clipboard", G_CALLBACK(+[](GtkTextView *widget, gpointer data) {
        g_signal_stop_emission_by_name(widget, "cut-clipboard");
        static_cast<Editor *>(data)->clipboard(true);
    }), this);
    g_signal_connect(view, "paste-clipboard", G_CALLBACK(+[](GtkTextView *widget, gpointer data) {
        g_signal_stop_emission_by_name(widget, "paste-clipboard");
        static_cast<Editor *>(data)->paste();
    }), this);
    g_signal_connect(view, "insert-at-cursor", G_CALLBACK(+[](GtkTextView *widget, const char *text, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (text && editor.insert_oversized(text))
            g_signal_stop_emission_by_name(widget, "insert-at-cursor");
    }), this);
    g_signal_connect(view, "preedit-changed", G_CALLBACK(+[](GtkTextView *, const char *text, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (editor.ime_checkpoint) return; // The context lifecycle owns the draft.
        const bool active = text && *text;
        if (editor.preediting == active)
            return;
        editor.preediting = active;
        editor.update_history_actions();
        if (!active)
            editor.schedule_scroll();
    }), this);
    g_signal_connect(buffer, "begin-user-action", G_CALLBACK(+[](GtkTextBuffer *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing && !editor.ime_checkpoint) {
            editor.grouping = true;
            editor.pending = editor.checkpoint();
        }
    }), this);
    g_signal_connect_after(buffer, "end-user-action", G_CALLBACK(+[](GtkTextBuffer *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing && !editor.ime_checkpoint && editor.grouping) {
            editor.grouping = false;
            editor.finish_action();
            if (editor.deferred_wrap || editor.deferred_source_row)
                editor.schedule_scroll();
            editor.schedule_presence();
        }
    }), this);
    g_signal_connect_after(buffer, "changed", G_CALLBACK(+[](GtkTextBuffer *, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing && !editor.ime_checkpoint && !editor.grouping)
            editor.finish_action();
    }), this);
    g_signal_connect(rows, "value-changed", G_CALLBACK(+[](GtkAdjustment *adjustment, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing)
            editor.scroll_to_source_row(static_cast<size_t>(gtk_adjustment_get_value(adjustment)));
    }), this);
    g_signal_connect(buffer, "insert-text", G_CALLBACK(+[](GtkTextBuffer *native, GtkTextIter *at,
                                                          gchar *text, gint length, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        const auto offset = gtk_text_iter_get_offset(at);
        if (!editor.installing && !editor.ime_checkpoint && (editor.refused || !editor.replace(offset, offset, {text, static_cast<size_t>(length)}))) {
            editor.refused = editor.grouping;
            g_signal_stop_emission_by_name(native, "insert-text");
        }
    }), this);
    g_signal_connect(buffer, "delete-range", G_CALLBACK(+[](GtkTextBuffer *native, GtkTextIter *first,
                                                           GtkTextIter *end, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (!editor.installing && !editor.ime_checkpoint && (editor.refused ||
            !editor.replace(gtk_text_iter_get_offset(first), gtk_text_iter_get_offset(end), {}))) {
            editor.refused = editor.grouping;
            g_signal_stop_emission_by_name(native, "delete-range");
        }
    }), this);
    g_signal_connect_after(buffer, "delete-range", G_CALLBACK(+[](GtkTextBuffer *native, GtkTextIter *first, GtkTextIter *end, gpointer data) {
        auto &editor = *static_cast<Editor *>(data);
        if (editor.installing || !editor.clear_context_after_delete || !editor.native_context_prefix
            || editor.boundaries.size() != editor.native_context_prefix + 1 || editor.boundaries.back() != 0
            || gtk_text_buffer_get_char_count(native) != int(editor.native_context_prefix)) return;
        editor.clear_context_after_delete = false; editor.native_context_prefix = false;
        const bool guarded = std::exchange(editor.installing, true);
        editor.boundaries.assign(1, 0);
        GtkTextIter a; GtkTextIter b; gtk_text_buffer_get_bounds(native, &a, &b); gtk_text_buffer_delete(native, &a, &b);
        gtk_text_buffer_get_start_iter(native, first); *end = *first;
        editor.installing = guarded;
    }), this);
}

Editor *owner(GtkWidget *widget) {
    return static_cast<Editor *>(g_object_get_data(G_OBJECT(widget), owner_key));
}

GtkWidget *mount_editor(std::unique_ptr<Editor> editor) {
    if (!editor->snapshot)
        return nullptr;
    auto *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    editor->mount(root);
    editor->show(0);
    g_object_set_data_full(G_OBJECT(root), owner_key, editor.release(), +[](gpointer pointer) {
        delete static_cast<Editor *>(pointer);
    });
    return root;
}

}

GtkWidget *create_editor(std::string_view text) {
    return mount_editor(std::make_unique<Editor>(text));
}

GtkWidget *create_collaborative_editor(uint32_t actor) {
    auto editor = std::make_unique<Editor>(std::string_view{});
    return editor->open_replica(actor) ? mount_editor(std::move(editor)) : nullptr;
}

bool editor_on_local_update(GtkWidget *widget, LocalReplicaUpdate callback) {
    return owner(widget)->on_local_update(std::move(callback));
}

bool editor_on_local_caret(GtkWidget *widget, LocalReplicaUpdate callback) {
    return owner(widget)->on_local_caret(std::move(callback));
}

bool editor_on_local_selection(GtkWidget *widget, LocalSelectionUpdate callback) {
    return owner(widget)->on_local_selection(std::move(callback));
}

bool editor_set_peer_selection(GtkWidget *widget, uint32_t actor, const RelativeSelection &selection, GdkRGBA color) {
    return owner(widget)->set_peer_selection(actor, selection, color);
}

std::optional<SourceSelection> editor_peer_selection(GtkWidget *widget, uint32_t actor) {
    return owner(widget)->peer_selection(actor);
}

bool editor_set_peer_caret(GtkWidget *widget, uint32_t actor, std::span<const uint8_t> anchor, GdkRGBA color) {
    return owner(widget)->set_peer_caret(actor, anchor, color);
}

std::optional<size_t> editor_peer_caret(GtkWidget *widget, uint32_t actor) {
    return owner(widget)->peer_caret(actor);
}

std::optional<std::vector<uint8_t>> editor_state_vector(GtkWidget *widget) {
    return owner(widget)->state_vector();
}

std::optional<uint32_t> editor_replica_actor(GtkWidget *widget) {
    return owner(widget)->actor_id();
}

bool editor_replica_idle(GtkWidget *widget) {
    return owner(widget)->replica_idle();
}

bool editor_history_confirmed(GtkWidget *widget, std::span<const uint8_t> update) {
    return owner(widget)->history_confirmed(update);
}

std::optional<std::vector<uint8_t>> editor_update_since(GtkWidget *widget, std::span<const uint8_t> vector) {
    return owner(widget)->update_since(vector);
}

ReplicaUpdate editor_apply_update(GtkWidget *widget, std::span<const uint8_t> update) {
    return owner(widget)->apply_update(update);
}

GtkTextView *editor_text_view(GtkWidget *editor) { return owner(editor)->view; }
GtkAdjustment *editor_source_rows(GtkWidget *editor) { return owner(editor)->rows; }
GtkAdjustment *editor_source_columns(GtkWidget *editor) { return owner(editor)->columns; }
std::optional<SourceSelection> editor_source_selection(GtkWidget *widget) {
    auto &editor = *owner(widget);
    if (editor.grouping || editor.pending || editor.installing) return std::nullopt;
    return editor.selection();
}

std::optional<size_t> editor_source_offset(GtkWidget *widget, int native_scalar_offset) {
    auto &editor = *owner(widget);
    if (editor.grouping || editor.pending || editor.installing || editor.ime_checkpoint || native_scalar_offset < 0
        || size_t(native_scalar_offset) >= editor.boundaries.size()) return std::nullopt;
    return editor.boundaries[size_t(native_scalar_offset)];
}

const HickEditorSnapshot *editor_snapshot(GtkWidget *editor) { return owner(editor)->published_snapshot(); }
void editor_open_find(GtkWidget *editor) { owner(editor)->open_find(); }

bool editor_reveal(GtkWidget *widget, size_t utf16) {
    auto &editor = *owner(widget);
    size_t line;
    return !editor.preediting && hick_editor_line_at(editor.snapshot.get(), utf16, &line) == HICK_EDITOR_OK &&
           editor.show(line, utf16);
}

void editor_on_document_coordinates(GtkWidget *widget, DocumentCoordinatesReady ready) {
    auto &editor = *owner(widget);
    editor.document_coordinates_ready = std::move(ready);
    if (editor.document_coordinates_ready) editor.prepare_document_coordinates();
}

DocumentCoordinates editor_capture_document_coordinates(GtkWidget *widget) {
    auto &editor = *owner(widget);
    if (editor.grouping || editor.pending || editor.installing || editor.ime_checkpoint || editor.document_coordinates_pending)
        return {nullptr, hick_editor_projection_close};
    const auto *source = editor.published_snapshot();
    if (!editor.document_coordinates || !hick_editor_projection_matches(editor.document_coordinates.get(), source)) {
        editor.document_coordinates = DocumentCoordinates(hick_editor_projection_try_open(source), hick_editor_projection_close);
        if (!editor.document_coordinates) {
            editor.prepare_document_coordinates();
            return {nullptr, hick_editor_projection_close};
        }
    }
    return {hick_editor_projection_try_open(source), hick_editor_projection_close};
}

SharedSource editor_capture_source(GtkWidget *widget) {
    auto &editor = *owner(widget);
    if (editor.grouping || editor.pending || editor.installing) return {};
    return SharedSource(editor.retain_source().release(), hick_editor_release);
}

std::shared_ptr<const ProseEndings> prepare_prose_endings(SharedSource source, std::vector<size_t> starts) {
    if (!source) return {};
    const auto length = hick_editor_utf16_length(source.get());
    size_t previous = 0;
    bool first = true;
    std::vector<ProseEndings::Paragraph> paragraphs;
    for (const auto at : starts) {
        if (at >= length || (!first && at <= previous)) return {};
        const auto head = read(source.get(), at, at + 1);
        if (!head) return {};
        auto ending = *head;
        if (ending == "\r" && at + 1 < length && read(source.get(), at + 1, at + 2) == "\n") ending += '\n';
        if (ending == "\n" && at > 0 && read(source.get(), at - 1, at) == "\r") return {};
        const size_t zero = 0;
        const std::unique_ptr<HickEditorParagraph, decltype(&hick_editor_paragraph_close)> checked(
            hick_editor_paragraph_open(bytes(ending), ending.size(), &zero, 1), hick_editor_paragraph_close);
        if (!checked) return {};
        size_t line = 0, next_line = 0;
        HickEditorRange row{}, next_row{};
        if (hick_editor_line_at(source.get(), at, &line) != HICK_EDITOR_OK
            || hick_editor_line_at(source.get(), at + ending.size(), &next_line) != HICK_EDITOR_OK
            || hick_editor_line_utf16(source.get(), line, &row) != HICK_EDITOR_OK
            || hick_editor_line_utf16(source.get(), next_line, &next_row) != HICK_EDITOR_OK) return {};
        if (!paragraphs.empty() && paragraphs.back().last_line == line) {
            paragraphs.back().end = next_row.end;
            paragraphs.back().last_line = next_line;
        } else paragraphs.push_back({row.start, next_row.end, line, next_line});
        previous = at;
        first = false;
    }
    return std::make_shared<const ProseEndings>(std::move(source), std::move(starts), std::move(paragraphs));
}

bool editor_set_prose_endings(GtkWidget *widget, std::shared_ptr<const ProseEndings> endings) {
    return owner(widget)->set_prose_endings(std::move(endings));
}

void editor_set_native_wrap(GtkWidget *widget, GtkWrapMode mode) {
    owner(widget)->set_native_wrap(mode);
}

void editor_set_code_wrap(GtkWidget *widget, bool enabled) {
    owner(widget)->set_native_wrap(enabled ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE, enabled);
}

void editor_set_prose_wrap(GtkWidget *widget, bool enabled) {
    owner(widget)->set_native_wrap(enabled ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE, false, enabled);
}

bool editor_enable_table_preview(GtkWidget *widget, bool enabled) {
    return owner(widget)->enable_tables(enabled);
}

bool editor_show_table_preview(GtkWidget *widget) {
    return owner(widget)->show_table_preview();
}

bool editor_set_equation_renderer(GtkWidget *widget, EquationRenderer renderer) {
    return owner(widget)->set_equation_renderer(std::move(renderer));
}

bool editor_show_equation_preview(GtkWidget *widget) {
    return owner(widget)->show_equation_preview();
}

EquationRenderer mathjax_renderer(std::string node, std::string helper) {
#ifdef HICK_EDITOR_GTK_MARKDOWN
    if (!node.empty() && !helper.empty()) {
        return [node = std::move(node), helper = std::move(helper)](std::string_view tex, bool inline_math) {
            return render_mathjax(node, helper, tex, inline_math);
        };
    }
#endif
    return {};
}

}
