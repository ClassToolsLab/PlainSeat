/**
 * @file functionpage.h
 * @brief 函数式换座方案页：左侧执行顺序、中间画布、右侧按步骤显示的编辑器。
 *
 * 选中执行项时：
 *  - 切换布局（组合）：画布显示目标布局的排布，可直接拖动小组/人员；
 *  - 换座（连线）：画布显示该连线的两层位点与箭头，可直接连线/删线；
 *  - 开启下一周：显示该周的步骤范围。
 * 未选中时显示当前运行态，可直接拖动小组/成员调整。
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
#ifndef FUNCTIONPAGE_H
#define FUNCTIONPAGE_H

#include <QWidget>

class PlainSeatStore;
class SeatCanvas;
class ClassroomLayoutEditor;
class ExecutionListWidget;
class RecordPropertyPanel;
class QLabel;
class QPushButton;

class FunctionPage : public QWidget {
    Q_OBJECT
public:
    explicit FunctionPage(PlainSeatStore *store, QWidget *parent = nullptr);

    /// 选中指定执行项（用于侧边栏「临时层」跳转）。
    void selectStep(int index);

private:
    void buildUi();
    void refreshAll();
    void scheduleRefreshAll();
    void refreshCanvas();
    void onStepSelected(int index);
    void onAddStep(int kind);
    void onRemoveStep();
    void onMoveStep(int delta);
    void onMoveStepTo(int from, int to);
    void onDuplicateStep();
    void showError(const QString &message);

    PlainSeatStore *m_store = nullptr;
    ExecutionListWidget *m_list = nullptr;
    RecordPropertyPanel *m_panel = nullptr;
    SeatCanvas *m_canvas = nullptr;
    ClassroomLayoutEditor *m_layoutEditor = nullptr;

    QLabel *m_status = nullptr;

    int m_stepIndex = -1;
    bool m_loading = false;
    bool m_refreshPending = false;
};

#endif // FUNCTIONPAGE_H
