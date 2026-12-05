#include "nagram/privacy/message_history_model.h"
#include "base/basic_types.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>

#include <algorithm>

namespace Nagram::Privacy {
namespace {

struct ParsedStore {
	std::vector<DeletedRecord> deleted;
	std::vector<EditedRecord> edited;
};

[[nodiscard]] QString Truncated(QString text) {
	if (text.size() > kMaxRecordTextLength) {
		text.truncate(kMaxRecordTextLength);
	}
	return text;
}

[[nodiscard]] std::optional<quint64> ReadPeer(const QJsonValue &value) {
	if (!value.isString()) {
		return std::nullopt;
	}
	auto ok = false;
	const auto parsed = value.toString().toULongLong(&ok);
	return (ok && parsed > 0) ? std::make_optional(parsed) : std::nullopt;
}

[[nodiscard]] std::optional<qint64> ReadInt64(const QJsonValue &value) {
	if (!value.isDouble()) {
		return std::nullopt;
	}
	const auto raw = value.toDouble();
	const auto parsed = static_cast<qint64>(raw);
	return (double(parsed) == raw)
		? std::make_optional(parsed)
		: std::nullopt;
}

[[nodiscard]] std::optional<DeletedRecord> ParseDeleted(
		const QJsonValue &value) {
	if (!value.isObject()) {
		return std::nullopt;
	}
	const auto obj = value.toObject();
	const auto peer = ReadPeer(obj.value(u"p"_q));
	const auto mid = ReadInt64(obj.value(u"m"_q));
	const auto tid = ReadInt64(obj.value(u"t"_q));
	const auto date = ReadInt64(obj.value(u"d"_q));
	const auto delDate = ReadInt64(obj.value(u"x"_q));
	if (!peer || !mid || !tid || !date || !delDate
		|| !obj.value(u"s"_q).isString()
		|| !obj.value(u"c"_q).isString()) {
		return std::nullopt;
	}
	return DeletedRecord{
		.peer = *peer,
		.messageId = *mid,
		.topicId = *tid,
		.date = *date,
		.deletedDate = *delDate,
		.sender = obj.value(u"s"_q).toString(),
		.text = obj.value(u"c"_q).toString(),
	};
}

[[nodiscard]] std::optional<EditedRecord> ParseEdited(
		const QJsonValue &value) {
	if (!value.isObject()) {
		return std::nullopt;
	}
	const auto obj = value.toObject();
	const auto peer = ReadPeer(obj.value(u"p"_q));
	const auto mid = ReadInt64(obj.value(u"m"_q));
	const auto date = ReadInt64(obj.value(u"d"_q));
	if (!peer || !mid || !date || !obj.value(u"c"_q).isString()) {
		return std::nullopt;
	}
	return EditedRecord{
		.peer = *peer,
		.messageId = *mid,
		.date = *date,
		.text = obj.value(u"c"_q).toString(),
	};
}

[[nodiscard]] std::optional<ParsedStore> ParseStore(const QByteArray &raw) {
	if (raw.isEmpty()) {
		return ParsedStore{};
	}
	if (raw.size() > kMaxHistoryStoreBytes) {
		return std::nullopt;
	}
	const auto doc = QJsonDocument::fromJson(raw);
	if (!doc.isObject()) {
		return std::nullopt;
	}
	const auto root = doc.object();
	if (root.value(u"v"_q).toInt() != 1
		|| !root.value(u"deleted"_q).isArray()
		|| !root.value(u"edited"_q).isArray()) {
		return std::nullopt;
	}
	auto result = ParsedStore{};
	for (const auto &entry : root.value(u"deleted"_q).toArray()) {
		const auto parsed = ParseDeleted(entry);
		if (!parsed) {
			return std::nullopt;
		}
		result.deleted.push_back(*parsed);
	}
	for (const auto &entry : root.value(u"edited"_q).toArray()) {
		const auto parsed = ParseEdited(entry);
		if (!parsed) {
			return std::nullopt;
		}
		result.edited.push_back(*parsed);
	}
	return result;
}

[[nodiscard]] QByteArray SerializeOnce(const ParsedStore &store) {
	if (store.deleted.empty() && store.edited.empty()) {
		return QByteArray();
	}
	auto delArr = QJsonArray();
	for (const auto &item : store.deleted) {
		delArr.push_back(QJsonObject{
			{ u"p"_q, QString::number(item.peer) },
			{ u"m"_q, double(item.messageId) },
			{ u"t"_q, double(item.topicId) },
			{ u"d"_q, double(item.date) },
			{ u"x"_q, double(item.deletedDate) },
			{ u"s"_q, item.sender },
			{ u"c"_q, item.text },
		});
	}
	auto edArr = QJsonArray();
	for (const auto &item : store.edited) {
		edArr.push_back(QJsonObject{
			{ u"p"_q, QString::number(item.peer) },
			{ u"m"_q, double(item.messageId) },
			{ u"d"_q, double(item.date) },
			{ u"c"_q, item.text },
		});
	}
	return QJsonDocument(QJsonObject{
		{ u"v"_q, 1 },
		{ u"deleted"_q, std::move(delArr) },
		{ u"edited"_q, std::move(edArr) },
	}).toJson(QJsonDocument::Compact);
}

[[nodiscard]] QByteArray SerializeBounded(ParsedStore &store) {
	while (int(store.deleted.size()) > kMaxDeletedRecords) {
		store.deleted.erase(store.deleted.begin());
	}
	while (int(store.edited.size()) > kMaxEditedRecords) {
		store.edited.erase(store.edited.begin());
	}
	auto out = SerializeOnce(store);
	while (out.size() > kMaxHistoryStoreBytes
		&& (!store.deleted.empty() || !store.edited.empty())) {
		if (store.deleted.size() >= store.edited.size()
			&& !store.deleted.empty()) {
			store.deleted.erase(store.deleted.begin());
		} else if (!store.edited.empty()) {
			store.edited.erase(store.edited.begin());
		}
		out = SerializeOnce(store);
	}
	return out;
}

} // namespace

bool ValidMessageHistoryStore(const QByteArray &raw) {
	return ParseStore(raw).has_value();
}

QByteArray AppendDeletedRecord(const QByteArray &raw, DeletedRecord record) {
	if (!record.peer || !record.messageId) {
		return raw;
	}
	record.sender = Truncated(std::move(record.sender));
	record.text = Truncated(std::move(record.text));
	auto store = ParseStore(raw).value_or(ParsedStore{});
	std::erase_if(store.deleted, [&](const DeletedRecord &existing) {
		return existing.peer == record.peer
			&& existing.messageId == record.messageId;
	});
	store.deleted.push_back(std::move(record));
	return SerializeBounded(store);
}

QByteArray AppendEditedRecord(const QByteArray &raw, EditedRecord record) {
	if (!record.peer || !record.messageId || record.text.isEmpty()) {
		return raw;
	}
	record.text = Truncated(std::move(record.text));
	auto store = ParseStore(raw).value_or(ParsedStore{});
	store.edited.push_back(std::move(record));
	return SerializeBounded(store);
}

std::vector<DeletedRecord> ReadDeletedRecords(
		const QByteArray &raw,
		quint64 peer) {
	auto store = ParseStore(raw);
	if (!store) {
		return {};
	}
	auto result = std::vector<DeletedRecord>();
	for (const auto &entry : store->deleted) {
		if (entry.peer == peer) {
			result.push_back(entry);
		}
	}
	return result;
}

std::vector<EditedRecord> ReadEditedRecords(
		const QByteArray &raw,
		quint64 peer,
		qint64 messageId) {
	auto store = ParseStore(raw);
	if (!store) {
		return {};
	}
	auto result = std::vector<EditedRecord>();
	for (const auto &entry : store->edited) {
		if (entry.peer == peer && entry.messageId == messageId) {
			result.push_back(entry);
		}
	}
	return result;
}

bool HasDeletedRecords(const QByteArray &raw, quint64 peer) {
	return !ReadDeletedRecords(raw, peer).empty();
}

bool HasEditedRecords(
		const QByteArray &raw,
		quint64 peer,
		qint64 messageId) {
	return !ReadEditedRecords(raw, peer, messageId).empty();
}

QByteArray ClearDeletedRecords(const QByteArray &raw, quint64 peer) {
	auto store = ParseStore(raw);
	if (!store) {
		return QByteArray();
	}
	std::erase_if(store->deleted, [&](const DeletedRecord &entry) {
		return entry.peer == peer;
	});
	return SerializeBounded(*store);
}

void RegisterHistoryOptions(Registry &registry) {
	Expects(registry.Add(kSaveDeletedMessages));
	Expects(registry.Add(kSaveMessagesHistory));
	Expects(registry.Add(kSaveForBots));
	Expects(registry.Add(kSemiTransparentDeleted));
	Expects(registry.Add(kDeletedMark));
	Expects(registry.Add(kMessageHistoryStore));
}

} // namespace Nagram::Privacy
