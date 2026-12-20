/*
 * VLC Chapters for OBS: Chapters dock
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <obs.h>
#include <obs-frontend-api.h>

#include <QWidget>
#include <QString>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSlider;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;

class ChapterDock : public QWidget {
	Q_OBJECT

public:
	explicit ChapterDock(QWidget *parent = nullptr);
	~ChapterDock() override;

	/* called from OBS threads; they queue work onto the UI thread */
	void queueSourceListRefresh();
	void queueChaptersReload();

private slots:
	void refreshSourceList();
	void reloadChapters();
	void pollStatus();
	void onSourceSelected(int index);
	void onFollowSceneToggled(bool checked);
	void onItemDoubleClicked(QTreeWidgetItem *item, int column);
	void onContextMenu(const QPoint &pos);
	void onFilterChanged(const QString &text);
	void onSeekReleased();
	void onPrevious();
	void onPlayPause();
	void onNext();
	void onAddTimestamp();
	void onExport();

private:
	obs_source_t *getSource() const; /* returns a new reference or nullptr; release it */
	void setSource(obs_source_t *source);
	void followCurrentScene();
	bool callProc(const char *name, calldata_t *cd) const;
	void jumpTo(int index);
	void highlightChapter(int index);
	void renameItem(QTreeWidgetItem *item);
	void deleteItem(QTreeWidgetItem *item);
	void updateButtons();

	static void chaptersChangedSignal(void *data, calldata_t *cd);
	static void chapterChangedSignal(void *data, calldata_t *cd);
	static void globalSourceSignal(void *data, calldata_t *cd);
	static void frontendEvent(enum obs_frontend_event event, void *data);

	obs_weak_source_t *weakSource = nullptr;
	int currentIndex = -1;
	bool updatingCombo = false;
	bool seeking = false;

	QComboBox *sourceCombo;
	QCheckBox *followScene;
	QLabel *nowPlaying;
	QLabel *timeLabel;
	QSlider *progress;
	QLineEdit *filter;
	QTreeWidget *list;
	QPushButton *prevButton;
	QPushButton *playButton;
	QPushButton *nextButton;
	QPushButton *addButton;
	QPushButton *exportButton;
	QTimer *timer;
};
