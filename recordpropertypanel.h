/**
 * @file recordpropertypanel.h
 * @brief 右侧属性面板：按选中执行项显示对应的布局 / 连线编辑器。
 *
 * @author ClassToolsLab
 *
 * Copyright 2025-2026 ClassToolsLab
 *
 * This file is part of ClassSuite.
 *
 * ClassSuite is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * ClassSuite is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with ClassSuite. If not, see <https://www.gnu.org/licenses/>.
 */
#ifndef RECORDPROPERTYPANEL_H
#define RECORDPROPERTYPANEL_H

#include <QWidget>

class PlainSeatStore;
class QComboBox;
class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;

class RecordPropertyPanel : public QWidget {
    Q_OBJECT
public:
    explicit RecordPropertyPanel(PlainSeatStore *store, QWidget *parent = nullptr);

    void setLayoutEditorWidget(QWidget *editor);
    void refresh();
    void setStepIndex(int index);

signals:
    /// 布局/连线或步骤参数发生变化，宿主需要刷新列表与画布。
    void recordsChanged();

private:
    QWidget *buildStepPage();
    QWidget *buildEditorPage();
    void refreshStepPage();
    void scheduleRefresh();
    void refreshLists();
    void onConnectionComboChanged();
    void onFromLayoutChanged();
    void onToLayoutChanged();
    void onFullPositionChanged();
    void onApplyMembersToggled(bool on);
    void onRenameRecord();
    void onNewLayout();
    void onNewConnection();
    void onRemoveRecord();
    void onPersistTemporary();
    void onEditPositionLayout();
    void onBackToRecords();
    void showPositionLayoutEditor(const QString &layoutId);
    void setRecordControlsVisible(bool visible);

    PlainSeatStore *m_store = nullptr;
    QStackedWidget *m_stack = nullptr;
    QWidget *m_stepPage = nullptr;
    QWidget *m_editorPage = nullptr;
    QWidget *m_editorHost = nullptr;
    QWidget *m_layoutEditor = nullptr;
    QVBoxLayout *m_stepRoot = nullptr;

    QWidget *m_funcBox = nullptr;
    QWidget *m_fullBox = nullptr;
    QComboBox *m_fullPositionCombo = nullptr;
    QCheckBox *m_applyMembersCheck = nullptr;
    QWidget *m_connectionBox = nullptr;
    QWidget *m_libraryBox = nullptr;
    QWidget *m_nameRow = nullptr;
    QWidget *m_opsRow = nullptr;
    QPushButton *m_newLayoutBtn = nullptr;
    QPushButton *m_newConnectionBtn = nullptr;
    QPushButton *m_editPositionBtn = nullptr;
    QPushButton *m_deleteBtn = nullptr;
    QPushButton *m_persistBtn = nullptr;
    QLabel *m_stepTitle = nullptr;
    QLabel *m_stepDetail = nullptr;
    QLabel *m_connectionSummary = nullptr;
    QComboBox *m_connectionCombo = nullptr;
    QComboBox *m_fromCombo = nullptr;
    QComboBox *m_toCombo = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QListWidget *m_layoutList = nullptr;
    QListWidget *m_fullLayoutList = nullptr;
    QListWidget *m_connectionList = nullptr;

    int m_stepIndex = -1;
    bool m_loading = false;
    bool m_refreshPending = false;
    bool m_editingPositionLayout = false;
};

#endif // RECORDPROPERTYPANEL_H
