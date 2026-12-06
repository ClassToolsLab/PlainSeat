/**
 * @file grouppage.h
 * @brief 小组名单页：小组增删改、颜色/布局模板、成员归属。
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
#ifndef GROUPPAGE_H
#define GROUPPAGE_H

#include <QWidget>

class PlainSeatStore;
class QComboBox;
class QLineEdit;
class QListWidget;
class QPushButton;

class GroupPage : public QWidget {
    Q_OBJECT
public:
    explicit GroupPage(PlainSeatStore *store, QWidget *parent = nullptr);

public slots:
    void refresh();

private slots:
    void onGroupSelected();
    void onAdd();
    void onRemove();
    void onRename();
    void onPickColor();
    void onLayoutChanged(int index);
    void onAddMembers();
    void onRemoveMembers();
    void onAutoSplit();
    void onSave();

private:
    QString currentGroupId() const;
    void rebuildMembers();

    PlainSeatStore *m_store = nullptr;
    QListWidget *m_groupList = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QPushButton *m_colorButton = nullptr;
    QComboBox *m_layoutCombo = nullptr;
    QListWidget *m_unassigned = nullptr;
    QListWidget *m_assigned = nullptr;
    bool m_loading = false;
    QColor m_pendingColor;
};

#endif // GROUPPAGE_H
