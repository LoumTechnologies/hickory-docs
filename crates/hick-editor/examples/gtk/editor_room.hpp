#pragma once

#include "rust_editor.hpp"

namespace hick_editor::gtk4 {

enum class RoomState { Connecting, Synced, Offline, Failed, Closing, CloseUnconfirmed, Closed };

// Configure with HICK_EDITOR_GTK_ROOMS. The room owns the local edit subscription.
bool editor_join_room(GtkWidget *editor, std::string endpoint);
std::optional<RoomState> editor_room_state(GtkWidget *editor);
bool editor_on_room_state(GtkWidget *editor, std::function<void(RoomState)> callback);
// False when no room exists or GTK is still editing a native action.
bool editor_request_room_close(GtkWidget *editor);
void editor_suspend_room(GtkWidget *editor);
void editor_resume_room(GtkWidget *editor);

}
