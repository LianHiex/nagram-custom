#pragma once

#include "nagram/core/options.h"

namespace Nagram::Privacy {

inline constexpr auto kGhostMode = Option<bool>{
	"nagram.ghostMode", Scope::Device, false,
	Category::Privacy, "lng_nagram_ghost_mode" };
inline constexpr auto kGhostDontReadMessages = Option<bool>{
	"nagram.ghostDontReadMessages", Scope::Device, true,
	Category::Privacy, "lng_nagram_ghost_dont_read_messages" };
inline constexpr auto kGhostDontReadStories = Option<bool>{
	"nagram.ghostDontReadStories", Scope::Device, true,
	Category::Privacy, "lng_nagram_ghost_dont_read_stories" };
inline constexpr auto kGhostDontSendOnline = Option<bool>{
	"nagram.ghostDontSendOnline", Scope::Device, true,
	Category::Privacy, "lng_nagram_ghost_dont_send_online" };
inline constexpr auto kGhostMarkReadAfterAction = Option<bool>{
	"nagram.ghostMarkReadAfterAction", Scope::Device, true,
	Category::Privacy, "lng_nagram_ghost_mark_read_after_action" };
inline constexpr auto kGhostSendOfflineAfterOnline = Option<bool>{
	"nagram.ghostSendOfflineAfterOnline", Scope::Device, true,
	Category::Privacy, "lng_nagram_ghost_offline_after_online" };

[[nodiscard]] constexpr bool GhostBlocksReadMessages(
		bool ghost,
		bool dontRead) {
	return ghost && dontRead;
}

[[nodiscard]] constexpr bool GhostBlocksReadStories(
		bool ghost,
		bool dontRead) {
	return ghost && dontRead;
}

[[nodiscard]] constexpr bool GhostBlocksOnline(
		bool ghost,
		bool dontOnline) {
	return ghost && dontOnline;
}

[[nodiscard]] constexpr bool GhostMarksReadOnAction(
		bool ghost,
		bool dontRead,
		bool markAfter) {
	return ghost && dontRead && markAfter;
}

[[nodiscard]] constexpr bool GhostSendsImmediateOffline(
		bool ghost,
		bool dontOnline,
		bool offlineAfter) {
	return ghost && dontOnline && offlineAfter;
}

inline void RegisterGhostOptions(Registry &registry) {
	Expects(registry.Add(kGhostMode));
	Expects(registry.Add(kGhostDontReadMessages));
	Expects(registry.Add(kGhostDontReadStories));
	Expects(registry.Add(kGhostDontSendOnline));
	Expects(registry.Add(kGhostMarkReadAfterAction));
	Expects(registry.Add(kGhostSendOfflineAfterOnline));
}

} // namespace Nagram::Privacy
