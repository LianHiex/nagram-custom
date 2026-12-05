#pragma once

#include "nagram/core/options.h"

#include <QtCore/QByteArray>
#include <QtCore/QString>

#include <vector>

namespace Nagram::Privacy {

inline constexpr auto kMaxDeletedRecords = 400;
inline constexpr auto kMaxEditedRecords = 400;
inline constexpr auto kMaxHistoryStoreBytes = 512 * 1024;
inline constexpr auto kMaxRecordTextLength = 4096;

struct DeletedRecord {
	quint64 peer = 0;
	qint64 messageId = 0;
	qint64 topicId = 0;
	qint64 date = 0;
	qint64 deletedDate = 0;
	QString sender;
	QString text;

	friend inline bool operator==(
		const DeletedRecord &,
		const DeletedRecord &) = default;
};

struct EditedRecord {
	quint64 peer = 0;
	qint64 messageId = 0;
	qint64 date = 0;
	QString text;

	friend inline bool operator==(
		const EditedRecord &,
		const EditedRecord &) = default;
};

[[nodiscard]] inline bool ValidDeletedMark(const QString &value) {
	return value.size() <= 32;
}

[[nodiscard]] bool ValidMessageHistoryStore(const QByteArray &raw);
[[nodiscard]] QByteArray AppendDeletedRecord(
	const QByteArray &raw,
	DeletedRecord record);
[[nodiscard]] QByteArray AppendEditedRecord(
	const QByteArray &raw,
	EditedRecord record);
[[nodiscard]] std::vector<DeletedRecord> ReadDeletedRecords(
	const QByteArray &raw,
	quint64 peer);
[[nodiscard]] std::vector<EditedRecord> ReadEditedRecords(
	const QByteArray &raw,
	quint64 peer,
	qint64 messageId);
[[nodiscard]] bool HasDeletedRecords(const QByteArray &raw, quint64 peer);
[[nodiscard]] bool HasEditedRecords(
	const QByteArray &raw,
	quint64 peer,
	qint64 messageId);
[[nodiscard]] QByteArray ClearDeletedRecords(
	const QByteArray &raw,
	quint64 peer);

inline constexpr auto kSaveDeletedMessages = Option<bool>{
	"nagram.saveDeletedMessages", Scope::Device, true,
	Category::Privacy, "lng_nagram_save_deleted_messages" };
inline constexpr auto kSaveMessagesHistory = Option<bool>{
	"nagram.saveMessagesHistory", Scope::Device, true,
	Category::Privacy, "lng_nagram_save_messages_history" };
inline constexpr auto kSaveForBots = Option<bool>{
	"nagram.saveForBots", Scope::Device, false,
	Category::Privacy, "lng_nagram_save_for_bots" };
inline constexpr auto kSemiTransparentDeleted = Option<bool>{
	"nagram.semiTransparentDeleted", Scope::Device, true,
	Category::Privacy, "lng_nagram_semi_transparent_deleted",
	static_cast<unsigned>(Flag::RefreshMessageView) };
inline const auto kDeletedMark = Option<QString>{
	"nagram.deletedMark", Scope::Device, QString(),
	Category::Privacy, "lng_nagram_deleted_mark",
	static_cast<unsigned>(Flag::RefreshMessageView), ValidDeletedMark };
inline const auto kMessageHistoryStore = Option<QByteArray>{
	"nagram.messageHistoryStore", Scope::Account, QByteArray(),
	Category::Privacy, "lng_nagram_save_deleted_messages",
	static_cast<unsigned>(Flag::Hidden)
		| static_cast<unsigned>(Flag::LocalOnly),
	ValidMessageHistoryStore };

void RegisterHistoryOptions(Registry &registry);

} // namespace Nagram::Privacy
