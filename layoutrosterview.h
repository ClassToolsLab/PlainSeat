/**
 * @file layoutrosterview.h
 * @brief 「布局与名单」合并视图（MVP 的 View 层）。
 *
 * 左侧小组与属性、右侧成员名单；小组布局的编辑已移至专门的「布局」页。
 * 所有写操作都转发给 LayoutRosterPresenter，视图本身不直接改 Model。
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
#ifndef LAYOUTROSTERVIEW_H
#define LAYOUTROSTERVIEW_H

#include <QWidget>

class LayoutRosterPresenter;
class QComboBox;
class QListWidget;
class QPushButton;

class LayoutRosterView : public QWidget {
    Q_OBJECT
public:
    explicit LayoutRosterView(LayoutRosterPresenter *presenter, QWidget *parent = nullptr);

private:
    QString currentGroupId() const;
    void refreshGroups();
    void refreshMembers();
    void onGroupSelected();
    void pickColor();
    void addMembers();
    void removeMembers();

    LayoutRosterPresenter *m_presenter = nullptr;
    QListWidget *m_groupList = nullptr;
    QPushButton *m_colorButton = nullptr;
    QComboBox *m_layoutCombo = nullptr;

    QListWidget *m_unassignedList = nullptr;
    QListWidget *m_assignedList = nullptr;
    bool m_loading = false;
};

#endif // LAYOUTROSTERVIEW_H
