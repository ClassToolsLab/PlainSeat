/**
 * @file mainpage.h
 * @brief 主界面：座位排布展示与周次执行。
 *
 * 本页保留原有展示形态：一块座位画布加周次工具条，支持手动拖动小组/成员。
 * 函数式换座的编辑（执行顺序、布局、连线、属性）请使用侧边栏「换座方案」。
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
#ifndef MAINPAGE_H
#define MAINPAGE_H

#include <QWidget>

class PlainSeatStore;
class SeatCanvas;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;

class MainPage : public QWidget {
    Q_OBJECT
public:
    explicit MainPage(PlainSeatStore *store, QWidget *parent = nullptr);

private:
    void buildUi();
    QWidget *buildWeekPanel(QWidget *parent);
    void refreshCanvas();
    void refreshWeekList();
    void refreshLayoutCombo();
    void updateToolbar();
    void onWeekSelected();
    void onSwitchToWeek();
    void onLayoutChanged();
    void onNextWeek();
    void onPrevWeek();
    void onReset();
    void showError(const QString &message);

    PlainSeatStore *m_store = nullptr;
    SeatCanvas *m_canvas = nullptr;
    QPushButton *m_prevBtn = nullptr;
    QPushButton *m_nextBtn = nullptr;
    QPushButton *m_resetBtn = nullptr;
    QLabel *m_weekLabel = nullptr;
    QLabel *m_tempLabel = nullptr;  ///< 当前周是否启用临时层
    QLabel *m_status = nullptr;

    QComboBox *m_layoutCombo = nullptr;  ///< 主界面切换布局（经临时层处理）
    bool m_layoutLoading = false;

    QListWidget *m_weekList = nullptr;   ///< 周列表：只预览，不允许拖动
    QPushButton *m_switchBtn = nullptr;  ///< 真正切换当前周
    int m_previewWeek = -1;              ///< -1 = 显示实时排布
    bool m_loading = false;
};

#endif // MAINPAGE_H
