#include "nagram/settings/privacy.h"

#include "nagram/privacy/options.h"
#include "nagram/privacy/ghost_model.h"
#include "nagram/privacy/message_history.h"
#include "nagram/settings/home.h"
#include "nagram/settings/restart.h"
#include "api/api_sensitive_content.h"
#include "apiwrap.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "main/main_session_settings.h"
#include "settings/settings_builder.h"
#include "settings/settings_common_session.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/layers/generic_box.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

namespace Nagram {
namespace {

using namespace ::Settings;
using namespace ::Settings::Builder;

class PrivacySection final : public Section<PrivacySection> {
public:
	PrivacySection(QWidget *parent, not_null<Window::SessionController*> controller)
	: Section(parent, controller) {
		const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
		build(content, kBuild);
		Ui::ResizeFitChild(this, content);
	}

	[[nodiscard]] rpl::producer<QString> title() override {
		return tr::lng_nagram_privacy();
	}

	static const SectionBuildMethod kBuild;
};

void AddToggle(
		SectionBuilder &builder,
		const Option<bool> &option,
		rpl::producer<QString> title,
		QString id,
		QStringList keywords) {
	const auto button = builder.addButton({
		.id = std::move(id),
		.title = std::move(title),
		.st = &st::settingsButtonNoIcon,
		.toggled = ForDevice().Value(option),
		.keywords = std::move(keywords),
	});
	if (button) {
		button->toggledChanges(
		) | rpl::on_next([option](bool value) {
			Expects(ForDevice().Set(option, value));
		}, button->lifetime());
	}
}

QString ProfileIdFormatLabel(int format) {
	return (format == 1)
		? tr::lng_nagram_id_bot_api(tr::now)
		: (format == 2)
		? tr::lng_nagram_id_raw(tr::now)
		: tr::lng_nagram_id_off(tr::now);
}

std::vector<QString> NameOrderLabels() {
	return {
		tr::lng_nagram_preview_follow(tr::now),
		tr::lng_nagram_name_order_first(tr::now),
		tr::lng_nagram_name_order_last(tr::now),
	};
}

std::vector<QString> PersianCalendarLabels() {
	return {
		tr::lng_nagram_reading_off(tr::now),
		tr::lng_nagram_persian_calendar_native(tr::now),
		tr::lng_nagram_persian_calendar_latin(tr::now),
	};
}

void ChoiceBox(
		not_null<Ui::GenericBox*> box,
		const Option<int> *option,
		const tr::phrase<> *title,
		std::vector<QString> labels,
		Window::SessionController *restart) {
	box->setTitle((*title)());
	const auto group = std::make_shared<Ui::RadiobuttonGroup>(
		ForDevice().Get(*option));
	for (auto value = 0; value != int(labels.size()); ++value) {
		box->addRow(object_ptr<Ui::Radiobutton>(
			box, group, value, labels[value],
			st::settingsSendType), st::settingsSendTypePadding);
	}
	group->setChangedCallback([=](int value) {
		if (ForDevice().Get(*option) != value) {
			Expects(ForDevice().Set(*option, value));
			if (restart) {
				ShowRestartPrompt(restart);
			}
		}
		box->closeBox();
	});
}

void ModerateDefaultsBox(not_null<Ui::GenericBox*> box) {
	box->setTitle(tr::lng_nagram_moderate_defaults());
	const auto current = ForDevice().Get(Privacy::kModerateDefaults);
	const auto labels = std::array{
		tr::lng_report_spam(tr::now),
		tr::lng_nagram_moderate_delete_all(tr::now),
		tr::lng_nagram_moderate_ban(tr::now),
	};
	auto checks = std::vector<not_null<Ui::Checkbox*>>();
	for (auto i = 0; i != int(labels.size()); ++i) {
		checks.push_back(box->addRow(object_ptr<Ui::Checkbox>(
			box, labels[i], (current & (1 << i)) != 0)));
	}
	box->addButton(tr::lng_settings_save(), [=] {
		auto value = 0;
		for (auto i = 0; i != int(checks.size()); ++i) {
			value |= checks[i]->checked() ? (1 << i) : 0;
		}
		Expects(ForDevice().Set(Privacy::kModerateDefaults, value));
		box->closeBox();
	});
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
}

void DeletedMarkBox(not_null<Ui::GenericBox*> box) {
	box->setTitle(tr::lng_nagram_deleted_mark());
	const auto field = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		Ui::InputField::Mode::SingleLine,
		tr::lng_nagram_deleted_mark_placeholder(),
		ForDevice().Get(Privacy::kDeletedMark)));
	field->setMaxLength(32);
	box->setFocusCallback([=] { field->setFocusFast(); });
	box->addButton(tr::lng_settings_save(), [=] {
		const auto value = field->getLastText().trimmed();
		if (ForDevice().Set(Privacy::kDeletedMark, value)) {
			box->closeBox();
		}
	});
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
}

void ProfileIdFormatBox(not_null<Ui::GenericBox*> box) {
	box->setTitle(tr::lng_nagram_profile_id_format());
	const auto group = std::make_shared<Ui::RadiobuttonGroup>(
		ForDevice().Get(Privacy::kProfileIdFormat));
	for (auto value = 0; value != 3; ++value) {
		box->addRow(object_ptr<Ui::Radiobutton>(
			box, group, value, ProfileIdFormatLabel(value),
			st::settingsSendType), st::settingsSendTypePadding);
	}
	group->setChangedCallback([=](int value) {
		Expects(ForDevice().Set(Privacy::kProfileIdFormat, value));
		box->closeBox();
	});
}

const auto kMeta = BuildHelper({
	.id = PrivacySection::Id(),
	.parentId = HomeId(),
	.title = &tr::lng_nagram_privacy,
	.icon = &st::menuIconLock,
}, [](SectionBuilder &builder) {
	const auto session = builder.session();
	const auto button = builder.addButton({
		.id = u"nagram/privacy/hide-my-phone"_q,
		.title = tr::lng_nagram_hide_my_phone(),
		.st = &st::settingsButtonNoIcon,
		.toggled = session->settings().phoneNumberHiddenValue(),
		.keywords = { u"phone"_q, u"number"_q },
	});
	if (button) {
		button->toggledChanges(
		) | rpl::on_next([=](bool value) {
			session->settings().setPhoneNumberHidden(value);
			session->saveSettingsDelayed();
		}, button->lifetime());
	}
	AddToggle(builder, Privacy::kDemoMode,
		tr::lng_nagram_demo_mode(),
		u"nagram/privacy/demo-mode"_q,
		{ u"presentation"_q, u"capture"_q });
	builder.addDividerText(tr::lng_nagram_demo_mode_note());
	AddToggle(builder, Privacy::kHideReadTime,
		tr::lng_nagram_hide_read_time(),
		u"nagram/privacy/hide-read-time"_q,
		{ u"read"_q, u"time"_q });
	AddToggle(builder, Privacy::kHideSharePhonePrompt,
		tr::lng_nagram_hide_share_phone_prompt(),
		u"nagram/privacy/hide-share-phone-prompt"_q,
		{ u"share"_q, u"phone"_q });
	AddToggle(builder, Privacy::kDoNotSharePhone,
		tr::lng_nagram_do_not_share_phone(),
		u"nagram/privacy/do-not-share-phone"_q,
		{ u"share"_q, u"phone"_q, u"contact"_q });
	builder.addDividerText(tr::lng_nagram_do_not_share_phone_about());
	AddToggle(builder, Privacy::kHideSendStatus,
		tr::lng_nagram_hide_send_status(),
		u"nagram/privacy/hide-send-status"_q,
		{ u"typing"_q, u"status"_q, u"activity"_q, u"upload"_q });
	builder.addDividerText(tr::lng_nagram_hide_send_status_about());
	AddToggle(builder, Privacy::kGhostMode,
		tr::lng_nagram_ghost_mode(),
		u"nagram/privacy/ghost-mode"_q,
		{ u"ghost"_q, u"stealth"_q, u"invisible"_q, u"read"_q });
	AddToggle(builder, Privacy::kGhostDontReadMessages,
		tr::lng_nagram_ghost_dont_read_messages(),
		u"nagram/privacy/ghost-dont-read-messages"_q,
		{ u"ghost"_q, u"read"_q, u"receipt"_q });
	AddToggle(builder, Privacy::kGhostDontReadStories,
		tr::lng_nagram_ghost_dont_read_stories(),
		u"nagram/privacy/ghost-dont-read-stories"_q,
		{ u"ghost"_q, u"story"_q, u"stories"_q });
	AddToggle(builder, Privacy::kGhostDontSendOnline,
		tr::lng_nagram_ghost_dont_send_online(),
		u"nagram/privacy/ghost-dont-send-online"_q,
		{ u"ghost"_q, u"online"_q, u"status"_q });
	AddToggle(builder, Privacy::kGhostMarkReadAfterAction,
		tr::lng_nagram_ghost_mark_read_after_action(),
		u"nagram/privacy/ghost-mark-read-after-action"_q,
		{ u"ghost"_q, u"read"_q, u"reply"_q });
	AddToggle(builder, Privacy::kGhostSendOfflineAfterOnline,
		tr::lng_nagram_ghost_offline_after_online(),
		u"nagram/privacy/ghost-offline-after-online"_q,
		{ u"ghost"_q, u"offline"_q, u"online"_q });
	builder.addDividerText(tr::lng_nagram_ghost_mode_about());
	AddToggle(builder, Privacy::kSaveDeletedMessages,
		tr::lng_nagram_save_deleted_messages(),
		u"nagram/privacy/save-deleted-messages"_q,
		{ u"deleted"_q, u"anti-recall"_q, u"revoke"_q });
	AddToggle(builder, Privacy::kSaveMessagesHistory,
		tr::lng_nagram_save_messages_history(),
		u"nagram/privacy/save-messages-history"_q,
		{ u"edit"_q, u"history"_q, u"revisions"_q });
	AddToggle(builder, Privacy::kSaveForBots,
		tr::lng_nagram_save_for_bots(),
		u"nagram/privacy/save-for-bots"_q,
		{ u"bot"_q, u"deleted"_q, u"history"_q });
	AddToggle(builder, Privacy::kSemiTransparentDeleted,
		tr::lng_nagram_semi_transparent_deleted(),
		u"nagram/privacy/semi-transparent-deleted"_q,
		{ u"deleted"_q, u"opacity"_q, u"transparent"_q });
	const auto markController = builder.controller();
	builder.addButton({
		.id = u"nagram/privacy/deleted-mark"_q,
		.title = tr::lng_nagram_deleted_mark(),
		.st = &st::settingsButtonNoIcon,
		.label = ForDevice().Value(Privacy::kDeletedMark)
			| rpl::map([](const QString &v) {
				return v.trimmed().isEmpty()
					? QString::fromUtf8("\xF0\x9F\xA7\xB9")
					: v.trimmed();
			}),
		.onClick = [=] { markController->show(Box(DeletedMarkBox)); },
		.keywords = { u"deleted"_q, u"mark"_q, u"badge"_q },
	});
	builder.addDividerText(tr::lng_nagram_save_deleted_about());
	AddToggle(builder, Privacy::kForceCopy,
		tr::lng_nagram_force_copy(),
		u"nagram/privacy/force-copy"_q,
		{ u"copy"_q, u"save"_q, u"protected"_q, u"forward"_q });
	builder.addDividerText(tr::lng_nagram_force_copy_about());
	AddToggle(builder, Privacy::kIgnoreContentRestrictions,
		tr::lng_nagram_ignore_restrictions(),
		u"nagram/privacy/ignore-restrictions"_q,
		{ u"restriction"_q, u"unavailable"_q });
	builder.addDividerText(tr::lng_nagram_ignore_restrictions_about());
	const auto sensitive = &session->api().sensitiveContent();
	if (builder.controller()) {
		sensitive->reload();
	}
	if (builder.controller() || sensitive->canChangeCurrent()) {
		builder.scope([&] {
			AddToggle(builder, Privacy::kSkipSensitiveWarning,
				tr::lng_nagram_skip_sensitive_warning(),
				u"nagram/privacy/skip-sensitive-warning"_q,
				{ u"sensitive"_q, u"18+"_q, u"spoiler"_q });
			builder.addDividerText(
				tr::lng_nagram_skip_sensitive_warning_about());
		}, sensitive->canChange());
	}
	const auto controller = builder.controller();
	builder.addButton({
		.id = u"nagram/privacy/profile-id-format"_q,
		.title = tr::lng_nagram_profile_id_format(),
		.st = &st::settingsButtonNoIcon,
		.label = ForDevice().Value(Privacy::kProfileIdFormat)
			| rpl::map(ProfileIdFormatLabel),
		.onClick = [=] { controller->show(Box(ProfileIdFormatBox)); },
		.keywords = { u"profile"_q, u"ID"_q },
	});
	AddToggle(builder, Privacy::kShowProfileDc,
		tr::lng_nagram_show_profile_dc(),
		u"nagram/privacy/show-profile-dc"_q,
		{ u"profile"_q, u"DC"_q });
	AddToggle(builder, Privacy::kShowRegistrationDate,
		tr::lng_nagram_show_registration_date(),
		u"nagram/privacy/show-registration-date"_q,
		{ u"profile"_q, u"registration"_q, u"date"_q });
	builder.addDividerText(tr::lng_nagram_show_registration_date_about());
	AddToggle(builder, Privacy::kHideProfileGifts,
		tr::lng_nagram_hide_profile_gifts(),
		u"nagram/privacy/hide-profile-gifts"_q,
		{ u"profile"_q, u"gifts"_q });
	AddToggle(builder, Privacy::kHideCreateTodo,
		tr::lng_nagram_hide_create_todo(),
		u"nagram/privacy/hide-create-todo"_q,
		{ u"todo"_q, u"list"_q });
	AddToggle(builder, Privacy::kAdminShortcuts,
		tr::lng_nagram_admin_shortcuts_option(),
		u"nagram/privacy/admin-shortcuts"_q,
		{ u"admin"_q, u"manage"_q, u"permissions"_q });
	const auto addChoice = [&](
			const Option<int> *option,
			const tr::phrase<> *title,
			std::vector<QString> (*labels)(),
			bool restart,
			QString id,
			QStringList keywords) {
		builder.addButton({
			.id = std::move(id),
			.title = (*title)(),
			.st = &st::settingsButtonNoIcon,
			.label = ForDevice().Value(*option)
				| rpl::map([=](int value) { return labels().at(value); }),
			.onClick = [=] {
				controller->show(Box(
					ChoiceBox,
					option,
					title,
					labels(),
					restart ? controller : nullptr));
			},
			.keywords = std::move(keywords),
		});
	};
	addChoice(&Privacy::kNameOrder,
		&tr::lng_nagram_name_order,
		NameOrderLabels,
		true,
		u"nagram/privacy/name-order"_q,
		{ u"name"_q, u"order"_q, u"last name"_q });
	addChoice(&Privacy::kPersianCalendar,
		&tr::lng_nagram_persian_calendar,
		PersianCalendarLabels,
		false,
		u"nagram/privacy/persian-calendar"_q,
		{ u"Persian"_q, u"Jalali"_q, u"calendar"_q });
	builder.addButton({
		.id = u"nagram/privacy/moderate-defaults"_q,
		.title = tr::lng_nagram_moderate_defaults(),
		.st = &st::settingsButtonNoIcon,
		.onClick = [=] { controller->show(Box(ModerateDefaultsBox)); },
		.keywords = { u"delete"_q, u"ban"_q, u"report"_q },
	});
	AddToggle(builder, Privacy::kUserpicAdminActions,
		tr::lng_nagram_userpic_admin_actions(),
		u"nagram/privacy/userpic-admin-actions"_q,
		{ u"admin"_q, u"ban"_q, u"permissions"_q, u"userpic"_q });
	AddToggle(builder, Privacy::kMentionAdminActions,
		tr::lng_nagram_mention_admin_actions(),
		u"nagram/privacy/mention-admin-actions"_q,
		{ u"admin"_q, u"ban"_q, u"permissions"_q, u"mention"_q });
	AddToggle(builder, Privacy::kKickDeleteMessages,
		tr::lng_nagram_kick_delete_messages(),
		u"nagram/privacy/kick-delete-messages"_q,
		{ u"admin"_q, u"remove"_q, u"delete"_q, u"members"_q });
	builder.addDividerText(tr::lng_nagram_admin_actions_about());
});

const SectionBuildMethod PrivacySection::kBuild = kMeta.build;

} // namespace

Settings::Type PrivacyId() {
	return PrivacySection::Id();
}

} // namespace Nagram
