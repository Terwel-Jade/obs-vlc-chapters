/*
 * VLC Chapters for OBS: Chapters dock
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "chapter-dock.hpp"

#include <obs-module.h>

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cstring>
#include <vector>

#define SOURCE_ID "vlc_chapters_source"
#define DOCK_ID "vlc-chapters-dock"

enum Column { COL_TIME = 0, COL_TITLE = 1, COL_ORIGIN = 2 };
enum Role { ROLE_INDEX = Qt::UserRole, ROLE_ORIGIN, ROLE_START };

static QString formatTime(long long ms)
{
	if (ms < 0)
		ms = 0;
	long long s = ms / 1000;
	long long h = s / 3600;
	long long m = (s / 60) % 60;
	s %= 60;
	if (h > 0)
		return QString::asprintf("%lld:%02lld:%02lld", h, m, s);
	return QString::asprintf("%lld:%02lld", m, s);
}

static QString originLabel(const QString &origin)
{
	if (origin == "user")
		return QString::fromUtf8(obs_module_text("Dock.OriginUser"));
	if (origin == "sidecar")
		return QString::fromUtf8(obs_module_text("Dock.OriginSidecar"));
	return QString::fromUtf8(obs_module_text("Dock.OriginEmbedded"));
}

static inline QString T(const char *key)
{
	return QString::fromUtf8(obs_module_text(key));
}

/* ------------------------------------------------------------------------- */

ChapterDock::ChapterDock(QWidget *parent) : QWidget(parent)
{
	sourceCombo = new QComboBox(this);
	followScene = new QCheckBox(T("Dock.FollowScene"), this);
	followScene->setChecked(true);

	nowPlaying = new QLabel(this);
	nowPlaying->setTextInteractionFlags(Qt::TextSelectableByMouse);
	timeLabel = new QLabel("0:00 / 0:00", this);
	progress = new QSlider(Qt::Horizontal, this);
	progress->setRange(0, 0);

	filter = new QLineEdit(this);
	filter->setPlaceholderText(T("Dock.Search"));
	filter->setClearButtonEnabled(true);

	list = new QTreeWidget(this);
	list->setColumnCount(3);
	list->setHeaderLabels({T("Dock.Time"), T("Dock.ColumnTitle"), T("Dock.Origin")});
	list->setRootIsDecorated(false);
	list->setUniformRowHeights(true);
	list->setSelectionMode(QAbstractItemView::SingleSelection);
	list->setContextMenuPolicy(Qt::CustomContextMenu);
	list->header()->setStretchLastSection(false);
	list->header()->setSectionResizeMode(COL_TIME, QHeaderView::ResizeToContents);
	list->header()->setSectionResizeMode(COL_TITLE, QHeaderView::Stretch);
	list->header()->setSectionResizeMode(COL_ORIGIN, QHeaderView::ResizeToContents);
	list->setToolTip(T("Dock.DoubleClickHint"));

	prevButton = new QPushButton(T("Dock.Previous"), this);
	playButton = new QPushButton(T("Dock.Play"), this);
	nextButton = new QPushButton(T("Dock.Next"), this);
	addButton = new QPushButton(T("Dock.AddTimestamp"), this);
	exportButton = new QPushButton(T("Dock.Export"), this);
	exportButton->setToolTip(T("Dock.ExportHint"));

	auto *sourceRow = new QHBoxLayout();
	sourceRow->addWidget(sourceCombo, 1);
	sourceRow->addWidget(followScene);

	auto *timeRow = new QHBoxLayout();
	timeRow->addWidget(progress, 1);
	timeRow->addWidget(timeLabel);

	auto *transport = new QHBoxLayout();
	transport->addWidget(prevButton);
	transport->addWidget(playButton);
	transport->addWidget(nextButton);

	auto *editRow = new QHBoxLayout();
	editRow->addWidget(addButton, 1);
	editRow->addWidget(exportButton);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(4, 4, 4, 4);
	layout->addLayout(sourceRow);
	layout->addWidget(nowPlaying);
	layout->addLayout(timeRow);
	layout->addWidget(filter);
	layout->addWidget(list, 1);
	layout->addLayout(transport);
	layout->addLayout(editRow);

	connect(sourceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ChapterDock::onSourceSelected);
	connect(followScene, &QCheckBox::toggled, this, &ChapterDock::onFollowSceneToggled);
	connect(list, &QTreeWidget::itemDoubleClicked, this, &ChapterDock::onItemDoubleClicked);
	connect(list, &QTreeWidget::customContextMenuRequested, this, &ChapterDock::onContextMenu);
	connect(filter, &QLineEdit::textChanged, this, &ChapterDock::onFilterChanged);
	connect(progress, &QSlider::sliderPressed, this, [this]() { seeking = true; });
	connect(progress, &QSlider::sliderReleased, this, &ChapterDock::onSeekReleased);
	connect(prevButton, &QPushButton::clicked, this, &ChapterDock::onPrevious);
	connect(playButton, &QPushButton::clicked, this, &ChapterDock::onPlayPause);
	connect(nextButton, &QPushButton::clicked, this, &ChapterDock::onNext);
	connect(addButton, &QPushButton::clicked, this, &ChapterDock::onAddTimestamp);
	connect(exportButton, &QPushButton::clicked, this, &ChapterDock::onExport);

	timer = new QTimer(this);
	timer->setInterval(250);
	connect(timer, &QTimer::timeout, this, &ChapterDock::pollStatus);
	timer->start();

	signal_handler_t *sh = obs_get_signal_handler();
	signal_handler_connect(sh, "source_create", globalSourceSignal, this);
	signal_handler_connect(sh, "source_destroy", globalSourceSignal, this);
	signal_handler_connect(sh, "source_rename", globalSourceSignal, this);
	obs_frontend_add_event_callback(frontendEvent, this);

	refreshSourceList();
	updateButtons();
}

ChapterDock::~ChapterDock()
{
	obs_frontend_remove_event_callback(frontendEvent, this);
	signal_handler_t *sh = obs_get_signal_handler();
	signal_handler_disconnect(sh, "source_create", globalSourceSignal, this);
	signal_handler_disconnect(sh, "source_destroy", globalSourceSignal, this);
	signal_handler_disconnect(sh, "source_rename", globalSourceSignal, this);
	setSource(nullptr);
}

/* ------------------------------------------------------------------------- */
/* OBS callbacks (any thread) -> UI thread                                   */

void ChapterDock::queueSourceListRefresh()
{
	QMetaObject::invokeMethod(this, "refreshSourceList", Qt::QueuedConnection);
}

void ChapterDock::queueChaptersReload()
{
	QMetaObject::invokeMethod(this, "reloadChapters", Qt::QueuedConnection);
}

void ChapterDock::globalSourceSignal(void *data, calldata_t *cd)
{
	obs_source_t *source = (obs_source_t *)calldata_ptr(cd, "source");
	if (source && strcmp(obs_source_get_unversioned_id(source), SOURCE_ID) == 0)
		static_cast<ChapterDock *>(data)->queueSourceListRefresh();
}

void ChapterDock::chaptersChangedSignal(void *data, calldata_t *)
{
	static_cast<ChapterDock *>(data)->queueChaptersReload();
}

void ChapterDock::chapterChangedSignal(void *data, calldata_t *cd)
{
	auto *dock = static_cast<ChapterDock *>(data);
	int index = (int)calldata_int(cd, "index");
	QMetaObject::invokeMethod(dock, [dock, index]() { dock->highlightChapter(index); }, Qt::QueuedConnection);
}

void ChapterDock::frontendEvent(enum obs_frontend_event event, void *data)
{
	auto *dock = static_cast<ChapterDock *>(data);
	switch (event) {
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
	case OBS_FRONTEND_EVENT_SCENE_CHANGED:
		dock->queueSourceListRefresh();
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CLEANUP:
	case OBS_FRONTEND_EVENT_EXIT:
		dock->setSource(nullptr);
		break;
	default:
		break;
	}
}

/* ------------------------------------------------------------------------- */
/* source selection                                                          */

obs_source_t *ChapterDock::getSource() const
{
	return weakSource ? obs_weak_source_get_source(weakSource) : nullptr;
}

void ChapterDock::setSource(obs_source_t *source)
{
	obs_source_t *old = getSource();
	if (old == source && (source || !weakSource)) {
		obs_source_release(old);
		return;
	}

	if (old) {
		signal_handler_t *sh = obs_source_get_signal_handler(old);
		signal_handler_disconnect(sh, "chapters_changed", chaptersChangedSignal, this);
		signal_handler_disconnect(sh, "chapter_changed", chapterChangedSignal, this);
		obs_source_release(old);
	}
	obs_weak_source_release(weakSource);
	weakSource = nullptr;

	if (source) {
		weakSource = obs_source_get_weak_source(source);
		signal_handler_t *sh = obs_source_get_signal_handler(source);
		signal_handler_connect(sh, "chapters_changed", chaptersChangedSignal, this);
		signal_handler_connect(sh, "chapter_changed", chapterChangedSignal, this);
	}

	currentIndex = -1;
	reloadChapters();
	updateButtons();
}

struct FindContext {
	obs_source_t *found;
	obs_source_t *firstHidden;
};

static bool findInScene(obs_scene_t *scene, obs_sceneitem_t *item, void *param)
{
	auto *ctx = static_cast<FindContext *>(param);
	obs_source_t *source = obs_sceneitem_get_source(item);
	UNUSED_PARAMETER(scene);

	if (ctx->found)
		return false;

	if (strcmp(obs_source_get_unversioned_id(source), SOURCE_ID) == 0) {
		if (obs_sceneitem_visible(item))
			ctx->found = source;
		else if (!ctx->firstHidden)
			ctx->firstHidden = source;
		return true;
	}

	obs_scene_t *nested = obs_scene_from_source(source);
	if (!nested)
		nested = obs_group_from_source(source);
	if (nested && obs_sceneitem_visible(item))
		obs_scene_enum_items(nested, findInScene, ctx);
	return true;
}

void ChapterDock::followCurrentScene()
{
	obs_source_t *sceneSource = obs_frontend_get_current_scene();
	obs_scene_t *scene = obs_scene_from_source(sceneSource);
	FindContext ctx = {nullptr, nullptr};

	if (scene)
		obs_scene_enum_items(scene, findInScene, &ctx);

	obs_source_t *target = ctx.found ? ctx.found : ctx.firstHidden;
	if (target) {
		int idx = sourceCombo->findData(QString::fromUtf8(obs_source_get_uuid(target)));
		if (idx >= 0 && idx != sourceCombo->currentIndex())
			sourceCombo->setCurrentIndex(idx);
		else if (idx >= 0)
			onSourceSelected(idx);
	}
	obs_source_release(sceneSource);
}

void ChapterDock::refreshSourceList()
{
	struct Entry {
		QString name;
		QString uuid;
	};
	std::vector<Entry> entries;

	obs_enum_sources(
		[](void *param, obs_source_t *source) {
			if (strcmp(obs_source_get_unversioned_id(source), SOURCE_ID) == 0) {
				auto *vec = static_cast<std::vector<Entry> *>(param);
				vec->push_back({QString::fromUtf8(obs_source_get_name(source)),
						QString::fromUtf8(obs_source_get_uuid(source))});
			}
			return true;
		},
		&entries);

	std::sort(entries.begin(), entries.end(),
		  [](const Entry &a, const Entry &b) { return a.name.localeAwareCompare(b.name) < 0; });

	QString selected = sourceCombo->currentData().toString();

	updatingCombo = true;
	sourceCombo->clear();
	for (const Entry &e : entries)
		sourceCombo->addItem(e.name, e.uuid);
	if (entries.empty())
		sourceCombo->addItem(T("Dock.NoSources"), QString());
	int idx = sourceCombo->findData(selected);
	sourceCombo->setCurrentIndex(idx >= 0 ? idx : 0);
	updatingCombo = false;

	if (followScene->isChecked())
		followCurrentScene();
	onSourceSelected(sourceCombo->currentIndex());
}

void ChapterDock::onSourceSelected(int index)
{
	if (updatingCombo)
		return;

	QString uuid = sourceCombo->itemData(index).toString();
	obs_source_t *source = uuid.isEmpty() ? nullptr : obs_get_source_by_uuid(uuid.toUtf8().constData());
	setSource(source);
	obs_source_release(source);
}

void ChapterDock::onFollowSceneToggled(bool checked)
{
	if (checked)
		followCurrentScene();
}

/* ------------------------------------------------------------------------- */
/* chapter list                                                              */

bool ChapterDock::callProc(const char *name, calldata_t *cd) const
{
	obs_source_t *source = getSource();
	if (!source)
		return false;
	bool ok = proc_handler_call(obs_source_get_proc_handler(source), name, cd);
	obs_source_release(source);
	return ok;
}

void ChapterDock::reloadChapters()
{
	calldata_t cd;
	calldata_init(&cd);
	QByteArray json;
	if (callProc("get_chapters", &cd)) {
		const char *str = calldata_string(&cd, "json");
		json = QByteArray(str ? str : "[]");
	}
	calldata_free(&cd);

	list->clear();
	const QJsonArray chapters = QJsonDocument::fromJson(json).array();
	for (const QJsonValue &v : chapters) {
		QJsonObject ch = v.toObject();
		auto *item = new QTreeWidgetItem(list);
		QString origin = ch["origin"].toString();
		long long start = (long long)ch["start_ms"].toDouble();
		item->setText(COL_TIME, formatTime(start));
		item->setText(COL_TITLE, ch["title"].toString());
		item->setText(COL_ORIGIN, originLabel(origin));
		item->setData(COL_TIME, ROLE_INDEX, ch["index"].toInt());
		item->setData(COL_TIME, ROLE_ORIGIN, origin);
		item->setData(COL_TIME, ROLE_START, start);
		item->setToolTip(COL_TITLE, ch["title"].toString());
	}

	onFilterChanged(filter->text());
	int keep = currentIndex;
	currentIndex = -2;
	highlightChapter(keep);
	updateButtons();
}

void ChapterDock::highlightChapter(int index)
{
	if (index == currentIndex)
		return;
	currentIndex = index;

	for (int i = 0; i < list->topLevelItemCount(); i++) {
		QTreeWidgetItem *item = list->topLevelItem(i);
		bool current = item->data(COL_TIME, ROLE_INDEX).toInt() == index;
		QFont font = item->font(COL_TITLE);
		font.setBold(current);
		for (int col = 0; col < list->columnCount(); col++)
			item->setFont(col, font);
		if (current)
			list->scrollToItem(item);
	}
}

void ChapterDock::onFilterChanged(const QString &text)
{
	for (int i = 0; i < list->topLevelItemCount(); i++) {
		QTreeWidgetItem *item = list->topLevelItem(i);
		bool match = text.isEmpty() || item->text(COL_TITLE).contains(text, Qt::CaseInsensitive) ||
			     item->text(COL_TIME).contains(text);
		item->setHidden(!match);
	}
}

void ChapterDock::jumpTo(int index)
{
	calldata_t cd;
	calldata_init(&cd);
	calldata_set_int(&cd, "index", index);
	callProc("jump_to", &cd);
	calldata_free(&cd);
}

void ChapterDock::onItemDoubleClicked(QTreeWidgetItem *item, int)
{
	if (item)
		jumpTo(item->data(COL_TIME, ROLE_INDEX).toInt());
}

void ChapterDock::renameItem(QTreeWidgetItem *item)
{
	bool ok = false;
	QString title = QInputDialog::getText(this, T("Dock.RenameTitle"), T("Dock.RenameLabel"), QLineEdit::Normal,
					      item->text(COL_TITLE), &ok);
	if (!ok)
		return;

	calldata_t cd;
	calldata_init(&cd);
	calldata_set_int(&cd, "index", item->data(COL_TIME, ROLE_INDEX).toInt());
	calldata_set_string(&cd, "title", title.toUtf8().constData());
	callProc("rename_marker", &cd);
	calldata_free(&cd);
}

void ChapterDock::deleteItem(QTreeWidgetItem *item)
{
	calldata_t cd;
	calldata_init(&cd);
	calldata_set_int(&cd, "index", item->data(COL_TIME, ROLE_INDEX).toInt());
	callProc("remove_marker", &cd);
	calldata_free(&cd);
}

void ChapterDock::onContextMenu(const QPoint &pos)
{
	QTreeWidgetItem *item = list->itemAt(pos);
	if (!item)
		return;

	bool isUser = item->data(COL_TIME, ROLE_ORIGIN).toString() == "user";
	QMenu menu(this);

	QAction *jump = menu.addAction(T("Dock.Jump"));
	QAction *copy = menu.addAction(T("Dock.CopyTimestamp"));
	menu.addSeparator();
	QAction *rename = menu.addAction(T("Dock.Rename"));
	QAction *remove = menu.addAction(T("Dock.Delete"));
	rename->setEnabled(isUser);
	remove->setEnabled(isUser);
	if (!isUser) {
		rename->setToolTip(T("Dock.OnlyUserEditable"));
		remove->setToolTip(T("Dock.OnlyUserEditable"));
		menu.setToolTipsVisible(true);
	}

	QAction *chosen = menu.exec(list->viewport()->mapToGlobal(pos));
	if (chosen == jump)
		jumpTo(item->data(COL_TIME, ROLE_INDEX).toInt());
	else if (chosen == copy)
		QApplication::clipboard()->setText(item->text(COL_TIME) + " " + item->text(COL_TITLE));
	else if (chosen == rename)
		renameItem(item);
	else if (chosen == remove)
		deleteItem(item);
}

/* ------------------------------------------------------------------------- */
/* status and transport                                                      */

void ChapterDock::pollStatus()
{
	obs_source_t *source = getSource();
	if (!source) {
		nowPlaying->setText(T("Dock.NothingSelected"));
		timeLabel->setText("0:00 / 0:00");
		progress->setRange(0, 0);
		return;
	}

	calldata_t cd;
	calldata_init(&cd);
	proc_handler_call(obs_source_get_proc_handler(source), "get_status", &cd);
	long long time = calldata_int(&cd, "time_ms");
	long long duration = calldata_int(&cd, "duration_ms");
	int index = (int)calldata_int(&cd, "index");
	const char *path = calldata_string(&cd, "path");
	QString file = path && *path ? QFileInfo(QString::fromUtf8(path)).fileName() : T("Dock.NotPlaying");
	calldata_free(&cd);

	enum obs_media_state state = obs_source_media_get_state(source);
	obs_source_release(source);

	nowPlaying->setText(file);
	nowPlaying->setToolTip(path ? QString::fromUtf8(path) : QString());
	timeLabel->setText(formatTime(time) + " / " + formatTime(duration));

	if (!seeking) {
		progress->setRange(0, duration > 0 ? (int)(duration / 100) : 0);
		progress->setValue((int)(time / 100));
	}

	playButton->setText(state == OBS_MEDIA_STATE_PLAYING ? T("Dock.Pause") : T("Dock.Play"));
	highlightChapter(index);
}

void ChapterDock::onSeekReleased()
{
	calldata_t cd;
	calldata_init(&cd);
	calldata_set_int(&cd, "ms", (long long)progress->value() * 100);
	callProc("seek_ms", &cd);
	calldata_free(&cd);
	seeking = false;
}

void ChapterDock::onPrevious()
{
	calldata_t cd;
	calldata_init(&cd);
	callProc("previous_chapter", &cd);
	calldata_free(&cd);
}

void ChapterDock::onNext()
{
	calldata_t cd;
	calldata_init(&cd);
	callProc("next_chapter", &cd);
	calldata_free(&cd);
}

void ChapterDock::onPlayPause()
{
	obs_source_t *source = getSource();
	if (!source)
		return;

	switch (obs_source_media_get_state(source)) {
	case OBS_MEDIA_STATE_PLAYING:
		obs_source_media_play_pause(source, true);
		break;
	case OBS_MEDIA_STATE_PAUSED:
		obs_source_media_play_pause(source, false);
		break;
	default:
		obs_source_media_restart(source);
		break;
	}
	obs_source_release(source);
}

void ChapterDock::onAddTimestamp()
{
	bool ok = false;
	QString title = QInputDialog::getText(this, T("Dock.AddTimestamp"), T("Dock.AddTimestampLabel"),
					      QLineEdit::Normal, QString(), &ok);
	if (!ok)
		return;

	calldata_t cd;
	calldata_init(&cd);
	calldata_set_string(&cd, "title", title.toUtf8().constData());
	callProc("add_marker", &cd);
	bool added = calldata_bool(&cd, "ok");
	calldata_free(&cd);

	if (!added)
		QMessageBox::information(this, T("Dock.AddTimestamp"), T("Dock.NothingPlaying"));
}

void ChapterDock::onExport()
{
	calldata_t cd;
	calldata_init(&cd);
	callProc("export_chapters", &cd);
	bool ok = calldata_bool(&cd, "ok");
	const char *path = calldata_string(&cd, "path");
	QString saved = path ? QString::fromUtf8(path) : QString();
	calldata_free(&cd);

	if (ok)
		QMessageBox::information(this, T("Dock.Export"), T("Dock.ExportDone").arg(saved));
	else
		QMessageBox::warning(this, T("Dock.Export"), T("Dock.ExportFailed"));
}

void ChapterDock::updateButtons()
{
	bool hasSource = weakSource != nullptr;
	bool hasChapters = list->topLevelItemCount() > 0;
	prevButton->setEnabled(hasSource && hasChapters);
	nextButton->setEnabled(hasSource && hasChapters);
	playButton->setEnabled(hasSource);
	addButton->setEnabled(hasSource);
	exportButton->setEnabled(hasSource && hasChapters);
}

/* ------------------------------------------------------------------------- */
/* module glue                                                               */

extern "C" void chapter_dock_load(void)
{
	auto *main = static_cast<QMainWindow *>(obs_frontend_get_main_window());
	auto *dock = new ChapterDock(main);
	if (!obs_frontend_add_dock_by_id(DOCK_ID, obs_module_text("Dock.Title"), dock))
		delete dock;
}
