#include "nagram/privacy/ghost.h"

#include "apiwrap.h"
#include "base/call_delayed.h"
#include "core/application.h"
#include "data/data_channel.h"
#include "data/data_histories.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "window/window_session_controller.h"
#include "styles/style_menu_icons.h"

namespace Nagram::Privacy {

bool GhostModeEnabled() {
	return ForDevice().Get(kGhostMode);
}

bool AllowSendReadMessages() {
	return !GhostBlocksReadMessages(
		ForDevice().Get(kGhostMode),
		ForDevice().Get(kGhostDontReadMessages));
}

bool AllowSendReadStories() {
	return !GhostBlocksReadStories(
		ForDevice().Get(kGhostMode),
		ForDevice().Get(kGhostDontReadStories));
}

bool AllowSendOnlinePackets() {
	return !GhostBlocksOnline(
		ForDevice().Get(kGhostMode),
		ForDevice().Get(kGhostDontSendOnline));
}

bool ShouldMarkReadAfterAction() {
	return GhostMarksReadOnAction(
		ForDevice().Get(kGhostMode),
		ForDevice().Get(kGhostDontReadMessages),
		ForDevice().Get(kGhostMarkReadAfterAction));
}

bool ShouldSendOfflineAfterOnline() {
	return GhostSendsImmediateOffline(
		ForDevice().Get(kGhostMode),
		ForDevice().Get(kGhostDontSendOnline),
		ForDevice().Get(kGhostSendOfflineAfterOnline));
}

void ScheduleOfflineAfterOnline(not_null<Main::Session*> session) {
	if (!ShouldSendOfflineAfterOnline() || Core::Quitting()) {
		return;
	}
	base::call_delayed(1500, session, [=] {
		if (!Core::Quitting() && !AllowSendOnlinePackets()) {
			session->api().request(MTPaccount_UpdateStatus(
				MTP_bool(true)
			)).send();
		}
	});
}

void ForceReadHistoryOnServer(not_null<History*> history) {
	const auto last = history->lastServerMessage();
	if (!last) {
		return;
	}
	const auto tillId = last->id;
	const auto session = &history->session();
	session->data().histories().sendRequest(
		history,
		Data::Histories::RequestType::ReadInbox,
		[=](Fn<void()> finish) {
			if (const auto channel = history->peer->asChannel()) {
				return session->api().request(MTPchannels_ReadHistory(
					channel->inputChannel(),
					MTP_int(tillId)
				)).done([=] {
					history->inboxRead(tillId, 0);
					ScheduleOfflineAfterOnline(session);
					finish();
				}).fail([=] {
					finish();
				}).send();
			}
			return session->api().request(MTPmessages_ReadHistory(
				history->peer->input(),
				MTP_int(tillId)
			)).done([=](const MTPmessages_AffectedMessages &result) {
				session->api().applyAffectedMessages(history->peer, result);
				history->inboxRead(tillId, 0);
				ScheduleOfflineAfterOnline(session);
				finish();
			}).fail([=] {
				finish();
			}).send();
		});
}

void HandleOutgoingInteraction(not_null<History*> history) {
	if (ShouldMarkReadAfterAction()) {
		ForceReadHistoryOnServer(history);
	} else {
		ScheduleOfflineAfterOnline(&history->session());
	}
}

void AddGhostPeerMenu(
		const Ui::Menu::MenuCallback &addAction,
		not_null<Window::SessionController*> controller,
		PeerData *peer) {
	if (!peer || peer->isSelf() || AllowSendReadMessages()) {
		return;
	}
	const auto chat = not_null(peer);
	addAction(
		tr::lng_nagram_ghost_read_now(tr::now),
		crl::guard(controller, [=] {
			ForceReadHistoryOnServer(chat->owner().history(chat));
		}),
		&st::menuIconMarkRead);
}

} // namespace Nagram::Privacy
