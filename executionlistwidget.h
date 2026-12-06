/**
 * @file executionlistwidget.h
 * @brief 左侧「执行顺序」编辑列表：函数（步骤）列表、行内参数与顺序操作。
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
#ifndef EXECUTIONLISTWIDGET_H
#define EXECUTIONLISTWIDGET_H

#include "plainseatstore.h"

#include <QHash>
#include <QWidget>

class QListWidget;
class QPushButton;

class ExecutionListWidget : public QWidget {
    Q_OBJECT
public:
    explicit ExecutionListWidget(PlainSeatStore *store, QWidget *parent = nullptr);

    void refresh();
    int currentIndex() const;
    void setCurrentIndex(int index);

signals:
    void currentStepChanged(int index);
    void addStepRequested(int kind); ///< int = plainseat::StepKind
    void removeStepRequested();
    void moveUpRequested();
    void moveDownRequested();
    void moveStepRequested(int from, int to);
    void duplicateStepRequested();
    /// 步骤参数（布局/连线/应用人员）变化，宿主需要刷新画布与属性面板。
    void stepParamsChanged();

private:
    QString labelForStep(int index) const;
    QWidget *makeRowWidget(int index);

    PlainSeatStore *m_store = nullptr;
    QListWidget *m_list = nullptr;
    QPushButton *m_upBtn = nullptr;
    QPushButton *m_downBtn = nullptr;
    QPushButton *m_deleteBtn = nullptr;
    QPushButton *m_duplicateBtn = nullptr;
    QHash<int, PlainSeatProblem> m_failures; ///< 不可用步骤索引 → 原因与类型
    QHash<int, PlainSeatProblem> m_weekProblems; ///< 不可用的周次 → 原因与类型
    bool m_loading = false;
};

#endif // EXECUTIONLISTWIDGET_H
