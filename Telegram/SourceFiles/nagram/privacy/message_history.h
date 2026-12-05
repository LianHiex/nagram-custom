#pragma once

#include "nagram/privacy/message_history_model.h"
#include "data/data_types.h"
#include "ui/widgets/menu/menu_add_action_callback.h"

class HistoryItem;
class PeerData;
struct HistoryMessageEdition;
namespace Window {
class SessionController;
} // namespace Window

namespace Nagram::Privacy {

[[nodiscard]] bool SaveDeletedMessages();
[[nodiscard]] bool SaveMessagesHistory();
[[nodiscard]] bool SemiTransparentDeleted();
[[nodiscard]] QString ActiveDeletedMark();

[[nodiscard]] bool ShouldSaveDeleted(not_null<HistoryItem*> item);
void ProcessMessageDelete(not_null<HistoryItem*> item);
void RecordEditedIfNeeded(
	not_null<HistoryItem*> existing,
	const HistoryMessageEdition &edition);

[[nodiscard]] bool HasItemEdits(not_null<HistoryItem*> item);
void ShowItemEditHistory(
	not_null<Window::SessionController*> controller,
	FullMsgId itemId);
void ShowPeerDeletedMessages(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);
void AddDeletedPeerMenu(
	const Ui::Menu::MenuCallback &addAction,
	not_null<Window::SessionController*> controller,
	PeerData *peer);

} // namespace Nagram::Privacy
