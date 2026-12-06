/**
 * @file swappage.h
 * @brief 换座页：换座法的编辑、应用，以及由换座法生成组合法。
 *
 * 换座法：方法式——方法只与位置有关，用户逐个「添加方法」，每个方法由「当前布局」
 *         指向「下一个布局」（相邻方法首尾自动相接，同一布局可多次出现）；
 *         末位自动补一个「接回起点」的方法。画布只显示这两层位点（两色、错开）
 *         并支持跨层连线。
 * 组合法不在本页编辑（主界面已可完整操作），只支持一键由换座法生成。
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
#ifndef SWAPPAGE_H
#define SWAPPAGE_H

#include <QWidget>

class PlainSeatStore;
class SeatCanvas;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

class SwapPage : public QWidget {
    Q_OBJECT
public:
    explicit SwapPage(PlainSeatStore *store, QWidget *parent = nullptr);

public slots:
    void refresh();

private slots:
    void onPlanSelected(int index);
    void onRenamePlan();
    void onAddPlan();
    void onRemovePlan();
    void onPlanEdited();

    void onCreateCombination();
    void onSeatGroupSwap(int fromSlot, int toSlot);

    void onAddMethod();
    void onDeleteMethod();
    void onMethodSelected(int row);
    void onFromLayoutChanged(int index);
    void onToLayoutChanged(int index);
    void onAutoComplete();
    void onClearMethod();
    void onAutoCloseToggled(bool on);
    void onNodeMarked(int index);
    void onClearTrace();

    void onValidate();
    void onApply();
    void onApplyPrev();
    void onReset();

private:
    void rebuildMethodList();
    void syncMethodCombos();
    void rebuildTrace();
    void updateStatus();
    void syncCanvas();
    QString currentPlanId() const { return m_planId; }

    PlainSeatStore *m_store = nullptr;
    SeatCanvas *m_canvas = nullptr;
    QComboBox *m_classroomCombo = nullptr;
    QComboBox *m_planCombo = nullptr;
    QLineEdit *m_planNameEdit = nullptr;
    SeatCanvas *m_seatPreview = nullptr; ///< 当前排布（拖动小组换位）
    QListWidget *m_methodList = nullptr;
    QComboBox *m_fromCombo = nullptr;
    QComboBox *m_toCombo = nullptr;
    QCheckBox *m_autoCloseCheck = nullptr;
    QPushButton *m_previewBtn = nullptr;
    QLabel *m_traceLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QString m_planId;        ///< 本页当前编辑的换座法方案（与全局活动方案解耦）
    QString m_traceLayoutId; ///< 被追踪位点所在的布局
    int m_traceIndex = -1;   ///< 被追踪位点的序号（-1 = 未追踪）
    int m_traceMethod = -1;  ///< 追踪起点所在的方法序号（-1 = 未追踪）
    bool m_showSeats = false; ///< true = 退出编辑、展示当前座位排布
    bool m_loading = false;
};

#endif // SWAPPAGE_H
