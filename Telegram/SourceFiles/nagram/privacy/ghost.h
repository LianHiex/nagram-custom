#pragma once

#include "nagram/privacy/ghost_model.h"
#include "ui/widgets/menu/menu_add_action_callback.h"

class History;
class PeerData;
namespace Main {
class Session;
} // namespace Main
namespace Window {
class SessionController;
} // namespace Window

namespace Nagram::Privacy {

[[nodiscard]] bool GhostModeEnabled();
[[nodiscard]] bool AllowSendReadMessages();
[[nodiscard]] bool AllowSendReadStories();
[[nodiscard]] bool AllowSendOnlinePackets();
[[nodiscard]] bool ShouldMarkReadAfterAction();
[[nodiscard]] bool ShouldSendOfflineAfterOnline();

void ScheduleOfflineAfterOnline(not_null<Main::Session*> session);
void ForceReadHistoryOnServer(not_null<History*> history);
void HandleOutgoingInteraction(not_null<History*> history);
void AddGhostPeerMenu(
	const Ui::Menu::MenuCallback &addAction,
	not_null<Window::SessionController*> controller,
	PeerData *peer);

} // namespace Nagram::Privacy
