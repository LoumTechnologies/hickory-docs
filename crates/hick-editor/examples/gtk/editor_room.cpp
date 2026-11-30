#include "editor_room.hpp"

#include <json-glib/json-glib.h>
#include <libsoup/soup.h>

#include <deque>
#include <map>
#include <memory>
#include <utility>

namespace hick_editor::gtk4 {
namespace {

constexpr char room_key[] = "hick-editor-room";
constexpr uint32_t sync_one = 0, sync_two = 1, update = 2;
constexpr size_t limit = 16 * 1024 * 1024;
constexpr size_t max_awareness = 128 * 1024;
constexpr size_t max_peers = 128;
constexpr size_t max_anchor = 64;
using Bytes = std::vector<uint8_t>;
using Root = std::unique_ptr<GtkWidget, decltype(&g_object_unref)>;

void write_varint(Bytes &frame, uint32_t number) {
    while (number >= 128) {
        frame.push_back((number & 127) | 128);
        number >>= 7;
    }
    frame.push_back(number);
}

struct Reader {
    std::span<const uint8_t> bytes;

    std::optional<uint32_t> number() {
        uint32_t value = 0;
        for (int shift = 0; shift <= 28 && !bytes.empty(); shift += 7) {
            const auto byte = bytes.front();
            bytes = bytes.subspan(1);
            if (shift == 28 && byte > 15)
                return std::nullopt;
            value |= uint32_t(byte & 127) << shift;
            if (byte < 128)
                return value;
        }
        return std::nullopt;
    }

    std::optional<std::span<const uint8_t>> payload() {
        const auto size = number();
        if (!size || *size > bytes.size())
            return std::nullopt;
        const auto data = bytes.first(*size);
        bytes = bytes.subspan(*size);
        return data;
    }
};

GdkRGBA actor_color(uint32_t actor) {
    constexpr GdkRGBA colors[] = {
        {0.22f, 0.51f, 0.94f, 1}, {0.84f, 0.32f, 0.36f, 1}, {0.10f, 0.64f, 0.40f, 1},
        {0.65f, 0.38f, 0.88f, 1}, {0.90f, 0.52f, 0.10f, 1}, {0.04f, 0.63f, 0.70f, 1},
    };
    return colors[actor % G_N_ELEMENTS(colors)];
}

std::optional<Bytes> read_anchor(JsonObject *object, const char *key) {
    auto *member = json_object_get_member(object, key);
    if (!member)
        return Bytes{};
    if (!JSON_NODE_HOLDS_ARRAY(member))
        return std::nullopt;
    auto *array = json_node_get_array(member);
    const auto count = json_array_get_length(array);
    if (count > max_anchor)
        return std::nullopt;
    Bytes anchor;
    anchor.reserve(count);
    for (guint index = 0; index < count; ++index) {
        auto *byte = json_array_get_element(array, index);
        if (!JSON_NODE_HOLDS_VALUE(byte) || json_node_get_value_type(byte) != G_TYPE_INT64)
            return std::nullopt;
        const auto value = json_node_get_int(byte);
        if (value < 0 || value > 255)
            return std::nullopt;
        anchor.push_back(static_cast<uint8_t>(value));
    }
    return anchor;
}

void write_anchor(std::string &json, const Bytes &anchor) {
    json += '[';
    for (size_t i = 0; i < anchor.size(); ++i) {
        if (i)
            json += ',';
        json += std::to_string(anchor[i]);
    }
    json += ']';
}

class Room final : public std::enable_shared_from_this<Room> {
public:
    explicit Room(GtkWidget *editor, uint32_t actor, std::string endpoint)
        : actor(actor), endpoint(std::move(endpoint)), session(soup_session_new(), g_object_unref) {
        g_weak_ref_init(&root, G_OBJECT(editor));
    }

    ~Room() {
        if (connection)
            g_signal_handlers_disconnect_by_data(connection.get(), this);
        send_presence(true);
        retire(false);
        g_weak_ref_clear(&root);
    }

    void start(GtkWidget *editor) {
        gtk_text_view_set_editable(editor_text_view(editor), FALSE);
        editor_on_local_update(editor, [weak = weak_from_this()](Bytes packet) {
            if (auto room = weak.lock(); room && room->state == RoomState::Synced)
                room->send(update, packet);
        });
        editor_on_local_selection(editor, [weak = weak_from_this()](RelativeSelection selection) {
            if (auto room = weak.lock()) {
                room->local_presence = std::move(selection);
                room->send_presence(false);
            }
        });
        dial();
    }

    void suspend() {
        if (state == RoomState::Closed || state == RoomState::Failed)
            return;
        if (state == RoomState::Closing) {
            close_unconfirmed();
            return;
        }
        suspended = true;
        send_presence(true);
        retire();
        transition(RoomState::Offline);
    }

    void resume() {
        if (state == RoomState::Closing || state == RoomState::Closed)
            return;
        suspended = false;
        dial();
    }

    bool close() {
        if (state == RoomState::Closed || state == RoomState::Closing)
            return true;
        auto widget = editor();
        if (!widget || !editor_replica_idle(widget.get()))
            return false;
        if (!admitted) {
            finish_close();
            return true;
        }
        if (state != RoomState::Synced || !connection) {
            close_unconfirmed();
            return true;
        }
        const auto vector = server_vector ? std::span<const uint8_t>(*server_vector)
                                          : std::span<const uint8_t>{};
        const auto diff = editor_update_since(widget.get(), vector);
        if (!diff) {
            close_unconfirmed();
            return true;
        }
        send_presence(true);
        if (!connection || state != RoomState::Synced) {
            close_unconfirmed();
            return true;
        }
        const auto attempt = generation;
        gtk_text_view_set_editable(editor_text_view(widget.get()), FALSE);
        if (attempt != generation || state != RoomState::Synced) {
            close_unconfirmed();
            return true;
        }
        transition(RoomState::Closing);
        if (state != RoomState::Closing)
            return true;
        deadline = g_timeout_add(8000, +[](gpointer data) -> gboolean {
            auto self = static_cast<Room *>(data)->shared_from_this();
            self->deadline = 0;
            self->close_unconfirmed();
            return G_SOURCE_REMOVE;
        }, this);
        send(sync_two, *diff);
        constexpr uint8_t empty_vector[]{0};
        if (state == RoomState::Closing)
            send(sync_one, empty_vector);
        return true;
    }

    RoomState state = RoomState::Connecting;
    std::function<void(RoomState)> changed;

private:
    struct Message { uint32_t kind; Bytes data; };
    struct Peer { uint32_t clock; gint64 seen; bool displayed; };

    Root editor() { return {GTK_WIDGET(g_weak_ref_get(&root)), g_object_unref}; }

    void transition(RoomState next) {
        if (state != next) {
            state = next;
            if (const auto notify = changed)
                notify(next);
        }
    }

    void finish_close() {
        retire();
        if (auto widget = editor()) {
            gtk_text_view_set_editable(editor_text_view(widget.get()), FALSE);
            editor_on_local_update(widget.get(), {});
            editor_on_local_selection(widget.get(), {});
        }
        transition(RoomState::Closed);
    }

    void close_unconfirmed() {
        suspended = true;
        retire();
        if (auto widget = editor())
            gtk_text_view_set_editable(editor_text_view(widget.get()), admitted);
        transition(RoomState::CloseUnconfirmed);
    }

    void dial() {
        if (suspended || connection || connecting || state == RoomState::Failed ||
            state == RoomState::Closed || state == RoomState::Closing)
            return;
        if (retry)
            g_source_remove(std::exchange(retry, 0));
        const std::unique_ptr<SoupMessage, decltype(&g_object_unref)> message(
            soup_message_new("GET", endpoint.c_str()), g_object_unref);
        if (!message) {
            fail();
            return;
        }
        transition(RoomState::Connecting);
        if (state != RoomState::Connecting || suspended || connection || connecting)
            return;
        replay_offline = admitted;
        soup_message_set_flags(message.get(), SOUP_MESSAGE_NO_REDIRECT);
        connecting.reset(g_cancellable_new());
        const auto attempt = ++generation;
        struct Connect { std::weak_ptr<Room> room; size_t generation; };
        soup_session_websocket_connect_async(session.get(), message.get(), nullptr, nullptr, G_PRIORITY_DEFAULT,
            connecting.get(), +[](GObject *source, GAsyncResult *result, gpointer data) {
                const std::unique_ptr<Connect> request(static_cast<Connect *>(data));
                std::unique_ptr<SoupWebsocketConnection, decltype(&g_object_unref)> socket(
                    soup_session_websocket_connect_finish(SOUP_SESSION(source), result, nullptr), g_object_unref);
                if (auto room = request->room.lock(); room && room->generation == request->generation) {
                    room->connecting.reset();
                    if (socket)
                        room->opened(socket.release());
                    else
                        room->disconnected();
                } else if (socket) {
                    soup_websocket_connection_close(socket.get(), SOUP_WEBSOCKET_CLOSE_GOING_AWAY, nullptr);
                }
            }, new Connect{weak_from_this(), attempt});
        deadline = g_timeout_add(8000, +[](gpointer data) -> gboolean {
            auto self = static_cast<Room *>(data)->shared_from_this();
            self->deadline = 0;
            self->disconnected();
            return G_SOURCE_REMOVE;
        }, this);
    }

    void opened(SoupWebsocketConnection *socket) {
        connection.reset(socket);
        soup_websocket_connection_set_max_incoming_payload_size(socket, limit);
        soup_websocket_connection_set_keepalive_interval(socket, 15);
#if SOUP_CHECK_VERSION(3, 6, 0)
        soup_websocket_connection_set_keepalive_pong_timeout(socket, 5);
#endif
        g_signal_connect(socket, "closed", G_CALLBACK(+[](SoupWebsocketConnection *, gpointer data) {
            static_cast<Room *>(data)->shared_from_this()->disconnected();
        }), this);
        g_signal_connect(socket, "error", G_CALLBACK(+[](SoupWebsocketConnection *, GError *, gpointer data) {
            static_cast<Room *>(data)->shared_from_this()->disconnected();
        }), this);
        g_signal_connect(socket, "message", G_CALLBACK(+[](SoupWebsocketConnection *, gint type, GBytes *frame, gpointer data) {
            if (type == SOUP_WEBSOCKET_DATA_BINARY)
                static_cast<Room *>(data)->shared_from_this()->receive(frame);
        }), this);
        auto widget = editor();
        const auto vector = widget ? editor_state_vector(widget.get()) : std::nullopt;
        if (vector)
            send(sync_one, *vector);
        else
            disconnected();
    }

    void retire(bool clear_presence = true) {
        ++generation;
        for (auto *timer : {&retry, &deadline, &drain_timer, &presence_timer}) {
            if (*timer)
                g_source_remove(std::exchange(*timer, 0));
        }
        if (connecting) {
            g_cancellable_cancel(connecting.get());
            connecting.reset();
        }
        if (auto *socket = connection.get()) {
            g_signal_handlers_disconnect_by_data(socket, this);
            if (soup_websocket_connection_get_state(socket) == SOUP_WEBSOCKET_STATE_OPEN)
                soup_websocket_connection_close(socket, SOUP_WEBSOCKET_CLOSE_GOING_AWAY, nullptr);
            connection.reset();
        }
        pending.clear();
        queued = 0;
        server_vector.reset();
        auto departed = std::exchange(peers, {});
        if (clear_presence) {
            if (auto widget = editor()) {
                for (const auto &entry : departed)
                    editor_set_peer_caret(widget.get(), entry.first, {}, actor_color(entry.first));
            }
        }
    }

    void disconnected() {
        if (state == RoomState::Closing) {
            close_unconfirmed();
            return;
        }
        retire();
        transition(RoomState::Offline);
        if (!suspended && state == RoomState::Offline && !retry) {
            retry = g_timeout_add(1000, +[](gpointer data) -> gboolean {
                auto self = static_cast<Room *>(data)->shared_from_this();
                self->retry = 0;
                self->dial();
                return G_SOURCE_REMOVE;
            }, this);
        }
    }

    void fail() {
        if (state == RoomState::Closing) {
            close_unconfirmed();
            return;
        }
        retire();
        if (auto widget = editor())
            gtk_text_view_set_editable(editor_text_view(widget.get()), FALSE);
        transition(RoomState::Failed);
    }

    void send(uint32_t kind, std::span<const uint8_t> data) {
        if (!connection || soup_websocket_connection_get_state(connection.get()) != SOUP_WEBSOCKET_STATE_OPEN)
            return;
        if (data.size() > limit - 16) {
            fail();
            return;
        }
        Bytes frame{0, 0};
        write_varint(frame, kind);
        write_varint(frame, static_cast<uint32_t>(data.size()));
        frame.insert(frame.end(), data.begin(), data.end());
        soup_websocket_connection_send_binary(connection.get(), frame.data(), frame.size());
    }

    void send_presence(bool departing) {
        if (state != RoomState::Synced || !connection ||
            soup_websocket_connection_get_state(connection.get()) != SOUP_WEBSOCKET_STATE_OPEN ||
            (!departing && local_presence.caret.empty()))
            return;
        std::string json;
        if (departing) {
            json = "null";
        } else {
            json = "{\"hickoryRustCaret\":";
            write_anchor(json, local_presence.caret);
            json += ",\"hickoryRustSelectionAnchor\":";
            write_anchor(json, local_presence.anchor);
            json += '}';
        }
        Bytes payload;
        write_varint(payload, 1);
        write_varint(payload, actor);
        write_varint(payload, ++presence_clock);
        write_varint(payload, static_cast<uint32_t>(json.size()));
        payload.insert(payload.end(), json.begin(), json.end());
        Bytes frame{0, 1};
        write_varint(frame, static_cast<uint32_t>(payload.size()));
        frame.insert(frame.end(), payload.begin(), payload.end());
        last_presence = g_get_monotonic_time();
        soup_websocket_connection_send_binary(connection.get(), frame.data(), frame.size());
    }

    void receive_presence(std::span<const uint8_t> data) {
        if (data.size() > max_awareness)
            return;
        auto widget = editor();
        if (!widget)
            return;
        const auto attempt = generation;
        Reader reader{data};
        const auto count = reader.number();
        if (!count || *count > max_peers * 4)
            return;
        for (uint32_t index = 0; index < *count; ++index) {
            const auto peer = reader.number();
            const auto clock = reader.number();
            const auto json = reader.payload();
            if (!peer || !clock || !json)
                return;
            if (*peer == actor || json->size() > 4096 ||
                (peers.size() >= max_peers && !peers.contains(*peer)))
                continue;
            const std::unique_ptr<JsonParser, decltype(&g_object_unref)> parser(json_parser_new(), g_object_unref);
            if (!json_parser_load_from_data(parser.get(), reinterpret_cast<const char *>(json->data()),
                                            json->size(), nullptr))
                continue;
            auto *node = json_parser_get_root(parser.get());
            if (!node || (!JSON_NODE_HOLDS_NULL(node) && !JSON_NODE_HOLDS_OBJECT(node)))
                continue;
            const bool departing = JSON_NODE_HOLDS_NULL(node);
            const auto previous = peers.find(*peer);
            if (previous != peers.end() &&
                (*clock < previous->second.clock || (*clock == previous->second.clock && !departing)))
                continue;
            if (departing) {
                editor_set_peer_caret(widget.get(), *peer, {}, actor_color(*peer));
            } else {
                auto *object = json_node_get_object(node);
                auto caret = read_anchor(object, "hickoryRustCaret");
                auto anchor = read_anchor(object, "hickoryRustSelectionAnchor");
                if (!caret || !anchor)
                    continue;
                editor_set_peer_selection(widget.get(), *peer, {std::move(*anchor), std::move(*caret)},
                                          actor_color(*peer));
            }
            if (attempt != generation)
                return;
            peers[*peer] = {*clock, g_get_monotonic_time(), !departing};
        }
    }

    void start_presence() {
        if (!presence_timer) {
            presence_timer = g_timeout_add_seconds(1, +[](gpointer data) -> gboolean {
                auto self = static_cast<Room *>(data)->shared_from_this();
                self->refresh_presence();
                return self->presence_timer ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
            }, this);
        }
        send_presence(false);
    }

    void refresh_presence() {
        auto widget = editor();
        if (!widget || state != RoomState::Synced)
            return;
        const auto now = g_get_monotonic_time();
        const auto attempt = generation;
        std::vector<uint32_t> expired;
        for (auto peer = peers.begin(); peer != peers.end();) {
            const auto age = now - peer->second.seen;
            if (age >= 30 * G_TIME_SPAN_SECOND && peer->second.displayed) {
                expired.push_back(peer->first);
                peer->second.displayed = false;
            }
            if (age >= 60 * G_TIME_SPAN_SECOND)
                peer = peers.erase(peer);
            else
                ++peer;
        }
        for (const auto peer : expired) {
            editor_set_peer_caret(widget.get(), peer, {}, actor_color(peer));
            if (attempt != generation)
                return;
        }
        if (now - last_presence >= 15 * G_TIME_SPAN_SECOND)
            send_presence(false);
    }

    void receive(GBytes *frame) {
        size_t length;
        const auto *data = static_cast<const uint8_t *>(g_bytes_get_data(frame, &length));
        if (!length || data[0] != 0)
            return;
        Reader reader{{data + 1, length - 1}};
        while (!reader.bytes.empty()) {
            const auto envelope = reader.number();
            if (envelope == 1) {
                if (auto presence = reader.payload()) {
                    if (state != RoomState::Closing)
                        receive_presence(*presence);
                    continue;
                }
                fail();
                return;
            }
            if (envelope && *envelope != 0)
                break;
            const auto kind = envelope ? reader.number() : std::nullopt;
            const auto packet = kind ? reader.payload() : std::nullopt;
            if (!kind || !packet || *kind > update) {
                fail();
                return;
            }
            const auto cost = packet->size() + 16;
            if (cost > limit - queued) {
                disconnected();
                return;
            }
            pending.push_back({*kind, Bytes(packet->begin(), packet->end())});
            queued += cost;
        }
        drain();
    }

    void drain() {
        if (drain_timer)
            return;
        auto widget = editor();
        if (!widget)
            return;
        while (connection && !pending.empty()) {
            auto &message = pending.front();
            if (state == RoomState::Closing) {
                if (message.kind == sync_two) {
                    if (editor_history_confirmed(widget.get(), message.data))
                        finish_close();
                    else
                        close_unconfirmed();
                    return;
                }
                queued -= message.data.size() + 16;
                pending.pop_front();
                continue;
            }
            if (message.kind == sync_one) {
                server_vector = std::move(message.data);
                queued -= server_vector->size() + 16;
                pending.pop_front();
            } else {
                const auto attempt = generation;
                const auto kind = message.kind;
                const auto cost = message.data.size() + 16;
                const auto result = editor_apply_update(widget.get(), message.data);
                if (attempt != generation)
                    return;
                if (result == ReplicaUpdate::Busy) {
                    drain_timer = g_timeout_add(25, +[](gpointer data) -> gboolean {
                        auto self = static_cast<Room *>(data)->shared_from_this();
                        self->drain_timer = 0;
                        self->drain();
                        return G_SOURCE_REMOVE;
                    }, this);
                    return;
                }
                if (result == ReplicaUpdate::Refused) {
                    fail();
                    return;
                }
                queued -= cost;
                pending.pop_front();
                if (kind == sync_two && state == RoomState::Connecting) {
                    if (deadline)
                        g_source_remove(std::exchange(deadline, 0));
                    admitted = true;
                    gtk_text_view_set_editable(editor_text_view(widget.get()), TRUE);
                    transition(RoomState::Synced);
                    if (state == RoomState::Synced)
                        start_presence();
                }
            }
            if (state == RoomState::Synced && replay_offline && server_vector) {
                replay_offline = false;
                const auto diff = editor_update_since(widget.get(), *server_vector);
                if (!diff) {
                    fail();
                    return;
                }
                send(sync_two, *diff);
            }
        }
    }

    GWeakRef root;
    uint32_t actor, presence_clock = 0;
    std::string endpoint;
    std::unique_ptr<SoupSession, decltype(&g_object_unref)> session;
    std::unique_ptr<GCancellable, decltype(&g_object_unref)> connecting{nullptr, g_object_unref};
    std::unique_ptr<SoupWebsocketConnection, decltype(&g_object_unref)> connection{nullptr, g_object_unref};
    size_t generation = 0, queued = 0;
    guint retry = 0, deadline = 0, drain_timer = 0;
    guint presence_timer = 0;
    bool suspended = false, admitted = false, replay_offline = false;
    std::deque<Message> pending;
    std::optional<Bytes> server_vector;
    gint64 last_presence = 0;
    RelativeSelection local_presence;
    std::map<uint32_t, Peer> peers;
};

std::shared_ptr<Room> get_room(GtkWidget *editor) {
    const auto *room = static_cast<const std::shared_ptr<Room> *>(g_object_get_data(G_OBJECT(editor), room_key));
    return room ? *room : nullptr;
}

}

bool editor_join_room(GtkWidget *editor, std::string endpoint) {
    const auto actor = editor_replica_actor(editor);
    if (get_room(editor) || !actor || !editor_state_vector(editor) ||
        hick_editor_utf16_length(editor_snapshot(editor)) != 0)
        return false;
    const std::unique_ptr<GUri, decltype(&g_uri_unref)> uri(g_uri_parse(endpoint.c_str(), G_URI_FLAGS_NONE, nullptr),
                                                           g_uri_unref);
    if (!uri || !g_uri_get_host(uri.get()) || !*g_uri_get_host(uri.get()) || g_uri_get_userinfo(uri.get()) ||
        (g_strcmp0(g_uri_get_scheme(uri.get()), "ws") && g_strcmp0(g_uri_get_scheme(uri.get()), "wss")))
        return false;
    auto room = std::make_shared<Room>(editor, *actor, std::move(endpoint));
    g_object_set_data_full(G_OBJECT(editor), room_key, new std::shared_ptr<Room>(room), +[](gpointer data) {
        delete static_cast<std::shared_ptr<Room> *>(data);
    });
    room->start(editor);
    return true;
}

std::optional<RoomState> editor_room_state(GtkWidget *editor) {
    const auto room = get_room(editor);
    return room ? std::optional{room->state} : std::nullopt;
}

bool editor_on_room_state(GtkWidget *editor, std::function<void(RoomState)> callback) {
    const auto room = get_room(editor);
    if (!room)
        return false;
    room->changed = std::move(callback);
    return true;
}

bool editor_request_room_close(GtkWidget *editor) {
    const auto room = get_room(editor);
    return room && room->close();
}

void editor_suspend_room(GtkWidget *editor) {
    if (const auto room = get_room(editor))
        room->suspend();
}

void editor_resume_room(GtkWidget *editor) {
    if (const auto room = get_room(editor))
        room->resume();
}

}
