#include "nagram/privacy/message_history.h"

#include "base/unixtime.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "history/history_item_edition.h"
#include "history/view/history_view_element.h"
#include "iv/iv_rich_page.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/labels.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>

namespace Nagram::Privacy {
namespace {

[[nodiscard]] QString FormatTimestamp(qint64 unixtime) {
	return (unixtime > 0)
		? base::unixtime::parse(TimeId(unixtime)).toString(
			u"yyyy-MM-dd HH:mm:ss"_q)
		: QString();
}

[[nodiscard]] QString ExtractItemText(not_null<HistoryItem*> item) {
	const auto &orig = item->originalText().text;
	if (!orig.isEmpty()) {
		return orig;
	}
	const auto preview = item->inReplyText().text;
	return preview.isEmpty() ? item->notificationText().text : preview;
}

} // namespace

bool SaveDeletedMessages() {
	return ForDevice().Get(kSaveDeletedMessages);
}

bool SaveMessagesHistory() {
	return ForDevice().Get(kSaveMessagesHistory);
}

bool SemiTransparentDeleted() {
	return ForDevice().Get(kSemiTransparentDeleted);
}

QString ActiveDeletedMark() {
	const auto custom = ForDevice().Get(kDeletedMark).trimmed();
	return custom.isEmpty() ? QString::fromUtf8("\xF0\x9F\xA7\xB9") : custom;
}

bool ShouldSaveDeleted(not_null<HistoryItem*> item) {
	if (!SaveDeletedMessages()
		|| item->isLocal()
		|| !IsServerMsgId(item->id)
		|| item->history()->peer->isSelf()) {
		return false;
	}
	if (const auto user = item->history()->peer->asUser()) {
		if (user->isBot() && !ForDevice().Get(kSaveForBots)) {
			return false;
		}
	}
	return true;
}

void ProcessMessageDelete(not_null<HistoryItem*> item) {
	if (!ShouldSaveDeleted(item)) {
		item->destroy();
		return;
	}
	if (item->ttlDestroyAt() > 0) {
		item->applyTTL(0);
	}
	if (!item->nagramDeleted()) {
		const auto session = &item->history()->session();
		const auto raw = ForAccount(session).Get(kMessageHistoryStore);
		const auto updated = AppendDeletedRecord(raw, DeletedRecord{
			.peer = item->history()->peer->id.value,
			.messageId = item->id.bare,
			.topicId = item->topicRootId().bare,
			.date = item->date(),
			.deletedDate = base::unixtime::now(),
			.sender = item->from()->name(),
			.text = ExtractItemText(item),
		});
		Expects(ForAccount(session).Set(kMessageHistoryStore, updated));
	}
	item->setNagramDeleted();
}

void RecordEditedIfNeeded(
		not_null<HistoryItem*> existing,
		const HistoryMessageEdition &edition) {
	if (!SaveMessagesHistory()
		|| existing->isLocal()
		|| !IsServerMsgId(existing->id)
		|| existing->author()->isSelf()
		|| edition.isEditHide) {
		return;
	}
	if (const auto user = existing->history()->peer->asUser()) {
		if (user->isBot() && !ForDevice().Get(kSaveForBots)) {
			return;
		}
	}
	const auto &msg = existing->originalText();
	const auto unchanged = edition.richPage
		? (Iv::FlattenRichPageSummary(edition.richPage) == msg)
		: (edition.textWithEntities == msg);
	if (unchanged || msg.empty()) {
		return;
	}
	const auto edited = existing->Get<HistoryMessageEdited>();
	const auto prevDate = edited ? edited->date : existing->date();
	const auto session = &existing->history()->session();
	const auto raw = ForAccount(session).Get(kMessageHistoryStore);
	const auto updated = AppendEditedRecord(raw, EditedRecord{
		.peer = existing->history()->peer->id.value,
		.messageId = existing->id.bare,
		.date = prevDate,
		.text = msg.text,
	});
	Expects(ForAccount(session).Set(kMessageHistoryStore, updated));
}

bool HasItemEdits(not_null<HistoryItem*> item) {
	const auto raw = ForAccount(&item->history()->session()).Get(
		kMessageHistoryStore);
	return HasEditedRecords(
		raw,
		item->history()->peer->id.value,
		item->id.bare);
}

void ShowItemEditHistory(
		not_null<Window::SessionController*> controller,
		FullMsgId itemId) {
	const auto session = &controller->session();
	const auto item = session->data().message(itemId);
	if (!item) {
		return;
	}
	const auto raw = ForAccount(session).Get(kMessageHistoryStore);
	const auto edits = ReadEditedRecords(
		raw,
		item->history()->peer->id.value,
		item->id.bare);
	if (edits.empty()) {
		return;
	}
	auto lines = QStringList();
	for (auto i = 0; i != int(edits.size()); ++i) {
		lines.push_back(u"[#"_q
			+ QString::number(i + 1)
			+ u" | "_q
			+ FormatTimestamp(edits[i].date)
			+ u"]\n"_q
			+ edits[i].text);
	}
	const auto currentEdited = item->Get<HistoryMessageEdited>();
	const auto nowStamp = FormatTimestamp(
		currentEdited ? currentEdited->date : item->date());
	lines.push_back(u"["_q
		+ tr::lng_nagram_edit_history_current(tr::now)
		+ u" | "_q
		+ nowStamp
		+ u"]\n"_q
		+ ExtractItemText(item));
	const auto fullText = lines.join(u"\n\n────────────────\n\n"_q);

	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(tr::lng_nagram_edit_history_title());
		const auto label = box->addRow(
			object_ptr<Ui::FlatLabel>(box, fullText, st::boxLabel));
		label->setSelectable(true);
		label->setBreakEverywhere(true);
		box->addButton(tr::lng_nagram_details_copy(), [=] {
			QGuiApplication::clipboard()->setText(fullText);
			box->showToast(tr::lng_nagram_details_copied(tr::now));
		});
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

void ShowPeerDeletedMessages(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto session = &controller->session();
	const auto peerId = peer->id.value;
	const auto raw = ForAccount(session).Get(kMessageHistoryStore);
	auto records = ReadDeletedRecords(raw, peerId);
	std::reverse(records.begin(), records.end());

	auto lines = QStringList();
	for (const auto &entry : records) {
		lines.push_back(entry.sender
			+ u"  ("_q
			+ FormatTimestamp(entry.date)
			+ u" -> "_q
			+ ActiveDeletedMark()
			+ u' '
			+ FormatTimestamp(entry.deletedDate)
			+ u")\n"_q
			+ entry.text);
	}
	const auto fullText = lines.isEmpty()
		? tr::lng_nagram_deleted_messages_empty(tr::now)
		: lines.join(u"\n\n────────────────\n\n"_q);
	const auto hasAny = !records.empty();

	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(tr::lng_nagram_deleted_messages());
		const auto label = box->addRow(
			object_ptr<Ui::FlatLabel>(box, fullText, st::boxLabel));
		label->setSelectable(true);
		label->setBreakEverywhere(true);
		if (hasAny) {
			box->addButton(tr::lng_nagram_details_copy(), [=] {
				QGuiApplication::clipboard()->setText(fullText);
				box->showToast(tr::lng_nagram_details_copied(tr::now));
			});
			box->addLeftButton(tr::lng_nagram_deleted_messages_clear(), [=] {
				const auto cur = ForAccount(session).Get(kMessageHistoryStore);
				Expects(ForAccount(session).Set(
					kMessageHistoryStore,
					ClearDeletedRecords(cur, peerId)));
				if (const auto history = session->data().historyLoaded(peer)) {
					auto items = std::vector<not_null<HistoryItem*>>();
					for (const auto &block : history->blocks) {
						for (const auto &view : block->messages) {
							if (view->data()->nagramDeleted()) {
								items.push_back(view->data());
							}
						}
					}
					for (const auto item : items) {
						item->destroy();
					}
				}
				box->closeBox();
			});
		}
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

void AddDeletedPeerMenu(
		const Ui::Menu::MenuCallback &addAction,
		not_null<Window::SessionController*> controller,
		PeerData *peer) {
	if (!peer || peer->isSelf()) {
		return;
	}
	const auto session = &controller->session();
	const auto hasSaved = HasDeletedRecords(
		ForAccount(session).Get(kMessageHistoryStore),
		peer->id.value);
	if (!SaveDeletedMessages() && !hasSaved) {
		return;
	}
	const auto chat = not_null(peer);
	addAction(
		tr::lng_nagram_deleted_messages(tr::now),
		crl::guard(controller, [=] {
			ShowPeerDeletedMessages(controller, chat);
		}),
		&st::menuIconDelete);
}

} // namespace Nagram::Privacy
