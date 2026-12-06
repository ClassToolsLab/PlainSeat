/**
 * @file layoutpage.h
 * @brief 「布局」页：编辑位置布局（仅位点）与小组布局（桌子模板）。
 *
 * 左侧编辑位置布局，右侧编辑小组布局；两个画布各自独立，互不影响。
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
#ifndef LAYOUTPAGE_H
#define LAYOUTPAGE_H

#include <QWidget>

class LayoutRosterPresenter;
class PlainSeatStore;
class SeatCanvas;
class QLineEdit;
class QListWidget;

class LayoutPage : public QWidget {
    Q_OBJECT
public:
    explicit LayoutPage(PlainSeatStore *store, QWidget *parent = nullptr);

private:
    QWidget *buildPositionSection(QWidget *parent);
    QWidget *buildGroupSection(QWidget *parent);
    void refreshGroupLayouts();
    void onGroupLayoutSelected();
    QString currentGroupLayoutId() const;

    PlainSeatStore *m_store = nullptr;
    LayoutRosterPresenter *m_presenter = nullptr;

    QListWidget *m_groupLayoutList = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    SeatCanvas *m_canvas = nullptr;
    bool m_loading = false;
};

#endif // LAYOUTPAGE_H
