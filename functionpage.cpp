/**
 * @file functionpage.cpp
 * @brief 函数式换座方案页实现。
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
#include "functionpage.h"

#include "classroomlayouteditor.h"
#include "executionlistwidget.h"
#include "plainseatstore.h"
#include "recordpropertypanel.h"
#include "seatcanvas.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

using namespace plainseat;

FunctionPage::FunctionPage(PlainSeatStore *store, QWidget *parent)
    : QWidget(parent), m_store(store) {
    buildUi();
    // 数据提交会同时发出多个信号；合并到下一次事件循环，避免重复重建列表/面板导致卡顿。
    connect(m_store, &PlainSeatStore::dataChanged, this, &FunctionPage::scheduleRefreshAll);
    connect(m_store, &PlainSeatStore::solutionChanged, this, &FunctionPage::scheduleRefreshAll);
    connect(m_store, &PlainSeatStore::assignmentChanged, this, &FunctionPage::refreshCanvas);
    connect(m_store, &PlainSeatStore::layoutChanged, this, &FunctionPage::refreshCanvas);
    refreshAll();
    if (m_store->solution().steps.isEmpty()) {
        m_stepIndex = -1;
    } else {
        m_stepIndex = 0;
        m_list->setCurrentIndex(0);
    }
    refreshAll();
}

void FunctionPage::buildUi() {
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 左：执行顺序。
    m_list = new ExecutionListWidget(m_store, this);
    m_list->setMaximumWidth(300);
    root->addWidget(m_list);

    // 中：工具条 + 画布。
    auto *center = new QWidget(this);
    auto *centerLayout = new QVBoxLayout(center);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(0);

    auto *toolbar = new QWidget(center);
    auto *toolbarLayout = new QHBoxLayout(toolbar);
    toolbarLayout->setContentsMargins(8, 6, 8, 6);
    m_status = new QLabel(toolbar);
    m_status->setStyleSheet(QStringLiteral("color:#6B7280;"));

    // 第一排：解决方案选择与新建（不放在设置页）。
    auto *solutionCombo = new QComboBox(toolbar);
    auto *newSolutionBtn = new QPushButton(QStringLiteral("新建解决方案"), toolbar);
    toolbarLayout->addWidget(new QLabel(QStringLiteral("解决方案"), toolbar));
    toolbarLayout->addWidget(solutionCombo);
    toolbarLayout->addWidget(newSolutionBtn);
    toolbarLayout->addStretch(1);
    toolbarLayout->addWidget(m_status);
    centerLayout->addWidget(toolbar);

    m_canvas = new SeatCanvas(m_store, center);
    centerLayout->addWidget(m_canvas, 1);
    root->addWidget(center, 1);

    // 右：按步骤显示的编辑器。
    m_panel = new RecordPropertyPanel(m_store, this);
    m_panel->setMaximumWidth(280);
    root->addWidget(m_panel);

    // 传入空画布，编辑器会在面板内自建一个小的布局画布。
    m_layoutEditor = new ClassroomLayoutEditor(m_store, nullptr, this);
    m_panel->setLayoutEditorWidget(m_layoutEditor);

    // 解决方案切换：新建后自动切换，切换会重置执行进度。
    auto refreshSolutions = [this, solutionCombo]() {
        if (!solutionCombo)
            return;
        const QSignalBlocker blocker(solutionCombo);
        solutionCombo->clear();
        for (const Solution &s : m_store->solutions())
            solutionCombo->addItem(s.name, s.id);
        const int index = solutionCombo->findData(m_store->activeSolutionId());
        if (index >= 0)
            solutionCombo->setCurrentIndex(index);
    };
    connect(solutionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this, solutionCombo](int) {
                const QString id = solutionCombo->currentData().toString();
                if (id.isEmpty() || id == m_store->activeSolutionId())
                    return;
                QString error;
                if (!m_store->setActiveSolution(id, &error))
                    QMessageBox::information(this, QStringLiteral("提示"), error);
            });
    connect(newSolutionBtn, &QPushButton::clicked, this, [this]() {
        QString error;
        if (!m_store->createSolution(&error))
            QMessageBox::information(this, QStringLiteral("提示"), error);
    });
    connect(m_store, &PlainSeatStore::solutionChanged, this, refreshSolutions);
    connect(m_store, &PlainSeatStore::dataChanged, this, refreshSolutions);
    refreshSolutions();

    connect(m_list, &ExecutionListWidget::currentStepChanged, this,
            &FunctionPage::onStepSelected);
    connect(m_list, &ExecutionListWidget::addStepRequested, this,
            &FunctionPage::onAddStep);
    connect(m_list, &ExecutionListWidget::removeStepRequested, this,
            &FunctionPage::onRemoveStep);
    connect(m_list, &ExecutionListWidget::moveUpRequested, this,
            [this]() { onMoveStep(-1); });
    connect(m_list, &ExecutionListWidget::moveDownRequested, this,
            [this]() { onMoveStep(1); });
    connect(m_list, &ExecutionListWidget::moveStepRequested, this,
            &FunctionPage::onMoveStepTo);
    connect(m_list, &ExecutionListWidget::duplicateStepRequested, this,
            &FunctionPage::onDuplicateStep);
    connect(m_list, &ExecutionListWidget::stepParamsChanged, this,
            &FunctionPage::refreshAll);
    connect(m_panel, &RecordPropertyPanel::recordsChanged, this,
            &FunctionPage::refreshAll);

    connect(m_canvas, &SeatCanvas::groupSwapRequested, this, [this](int from, int to) {
        const Step *step = m_store->stepAt(m_stepIndex);
        bool ok = false;
        if (step && step->kind == StepKind::SwitchLayout)
            ok = m_store->swapGroupSlotsInFullLayout(step->layoutId, from, to);
        else if (!step)
            ok = m_store->swapGroupSlots(from, to);
        if (ok)
            refreshCanvas();
    });
    connect(m_canvas, &SeatCanvas::memberDropRequested, this,
            [this](const QString &personId, int fromSlot, int fromDesk, int toSlot,
                   int toDesk) {
                const Step *step = m_store->stepAt(m_stepIndex);
                bool ok = false;
                if (step && step->kind == StepKind::SwitchLayout)
                    ok = m_store->movePersonInFullLayout(step->layoutId, personId, fromSlot,
                                                         fromDesk, toSlot, toDesk);
                else if (!step)
                    ok = m_store->movePersonToSeat(personId, fromSlot, fromDesk, toSlot,
                                                   toDesk);
                if (ok)
                    refreshCanvas();
            });
    connect(m_canvas, &SeatCanvas::connectionEdited, this, [this]() {
        m_panel->refresh();
        m_canvas->reload();
    });
}

void FunctionPage::scheduleRefreshAll() {
    if (m_refreshPending)
        return;
    m_refreshPending = true;
    QTimer::singleShot(0, this, [this]() {
        m_refreshPending = false;
        refreshAll();
    });
}

void FunctionPage::selectStep(int index) {
    if (index < 0 || index >= m_store->solution().steps.size())
        return;
    m_stepIndex = index;
    refreshAll();
    m_list->setCurrentIndex(index);
    m_panel->setStepIndex(index);
    refreshCanvas();
}

void FunctionPage::refreshAll() {
    if (m_loading)
        return;
    m_loading = true;
    m_list->refresh();
    if (m_stepIndex >= m_store->solution().steps.size()) {
        m_stepIndex = m_list->currentIndex();
        if (m_stepIndex < 0 && !m_store->solution().steps.isEmpty())
            m_stepIndex = 0;
    }
    m_list->setCurrentIndex(m_stepIndex);
    m_panel->setStepIndex(m_stepIndex);
    m_loading = false;
    refreshCanvas();
}

void FunctionPage::refreshCanvas() {
    const Step *step = m_store->stepAt(m_stepIndex);
    if (step && step->kind == StepKind::SwapSeats) {
        m_canvas->clearPreview();
        m_canvas->setMode(SeatCanvas::ConnectionEdit);
        m_canvas->setConnectionId(step->connectionId);
        m_canvas->reload();

        // 只有连线需要校验“上一步结果布局 = 连线要求布局”；组合没有这个限制。
        const ConnectionRecord *connection = m_store->connection(step->connectionId);
        QString hint;
        if (!connection) {
            hint = QStringLiteral("⚠ 该换座步骤尚未选择连线。");
        } else if (m_stepIndex > 0) {
            const StepPreview previous = m_store->previewAtStep(m_stepIndex - 1);
            if (!previous.layoutId.isEmpty() &&
                previous.layoutId != connection->fromLayoutId) {
                const ClassroomLayout *prevLayout =
                    m_store->classroomLayout(previous.layoutId);
                const ClassroomLayout *required =
                    m_store->classroomLayout(connection->fromLayoutId);
                hint = QStringLiteral(
                           "⚠ 上一步结果是「%1」，该连线要求「%2」，执行到这一步会失败。")
                           .arg(prevLayout ? prevLayout->name : previous.layoutId,
                                required ? required->name : connection->fromLayoutId);
            }
        }
        m_status->setText(hint);
        return;
    }

    if (step) {
        if (step->kind == StepKind::SwitchLayout) {
            // 组合直接显示它引用的完整布局，拖动与写回使用同一份数据。
            const FullLayout *full = m_store->fullLayout(step->layoutId);
            const ClassroomLayout *position =
                full ? m_store->classroomLayout(full->positionLayoutId) : nullptr;
            m_canvas->setMode(SeatCanvas::SeatView);
            if (full && position) {
                m_canvas->setClassroomLayoutId(position->id);
                m_canvas->setPreview(position->id, full->assignment, full->seats);
                m_canvas->setPreviewEditable(true);
                m_status->setText(
                    QStringLiteral("组合：完整布局「%1」，拖动小组/人员即可编辑。")
                        .arg(full->name));
            } else {
                m_canvas->clearPreview();
                m_canvas->setClassroomLayoutId(position ? position->id : QString());
                m_status->setText(QStringLiteral("该组合引用的完整布局或位置布局缺失。"));
            }
            m_canvas->reload();
            return;
        }
        const StepPreview preview = m_store->previewAtStep(m_stepIndex);
        m_canvas->setMode(SeatCanvas::SeatView);
        m_canvas->setClassroomLayoutId(preview.layoutId);
        m_canvas->setPreview(preview.layoutId, preview.assignment, preview.seats);
        m_canvas->setPreviewEditable(false);
        if (!preview.warnings.isEmpty())
            m_status->setText(preview.warnings.first());
        else
            m_status->setText(QStringLiteral("执行到这里的真实排布（只读）。"));
        m_canvas->reload();
        return;
    }

    m_canvas->setMode(SeatCanvas::SeatView);
    m_canvas->clearPreview();
    m_canvas->setClassroomLayoutId(m_store->activeClassroomLayoutId());
    m_canvas->setPreviewEditable(false);
    m_canvas->reload();
}

void FunctionPage::onStepSelected(int index) {
    if (m_loading)
        return;
    m_stepIndex = index;
    m_panel->setStepIndex(index);
    refreshCanvas();
}

void FunctionPage::onAddStep(int kind) {
    QString error;
    const StepKind stepKind = static_cast<StepKind>(kind);
    const int index = m_store->insertStep(stepKind, m_stepIndex + 1, &error);
    if (index < 0) {
        showError(error);
        return;
    }
    m_stepIndex = index;
    refreshAll();
    m_list->setCurrentIndex(index);
    m_panel->setStepIndex(index);
    refreshCanvas();
}

void FunctionPage::onDuplicateStep() {
    if (m_stepIndex < 0)
        return;
    QString error;
    const int index = m_store->duplicateStep(m_stepIndex, &error);
    if (index < 0) {
        showError(error);
        return;
    }
    m_stepIndex = index;
    refreshAll();
    m_list->setCurrentIndex(index);
    m_panel->setStepIndex(index);
    refreshCanvas();
}

void FunctionPage::onRemoveStep() {
    if (m_stepIndex < 0)
        return;
    QString error;
    if (!m_store->removeStep(m_stepIndex, &error)) {
        showError(error);
        return;
    }
    m_stepIndex = qMin(m_stepIndex, m_store->solution().steps.size() - 1);
    refreshAll();
    m_list->setCurrentIndex(m_stepIndex);
    m_panel->setStepIndex(m_stepIndex);
    refreshCanvas();
}

void FunctionPage::onMoveStep(int delta) {
    if (m_stepIndex < 0)
        return;
    const int target = m_stepIndex + delta;
    const QString movedId = m_store->solution().steps.at(m_stepIndex).id;
    if (!m_store->moveStep(m_stepIndex, target))
        return;
    // 临时层可能被移到该周末尾，以实际位置为准。
    int actual = target;
    const auto &steps = m_store->solution().steps;
    for (int i = 0; i < steps.size(); ++i) {
        if (steps.at(i).id == movedId) {
            actual = i;
            break;
        }
    }
    m_stepIndex = actual;
    refreshAll();
    m_list->setCurrentIndex(actual);
    m_panel->setStepIndex(actual);
    refreshCanvas();
}

void FunctionPage::onMoveStepTo(int from, int to) {
    if (from < 0 || from >= m_store->solution().steps.size())
        return;
    const QString movedId = m_store->solution().steps.at(from).id;
    if (!m_store->moveStep(from, to))
        return;
    // 临时层可能被移到该周末尾，以实际位置为准。
    int actual = to;
    const auto &steps = m_store->solution().steps;
    for (int i = 0; i < steps.size(); ++i) {
        if (steps.at(i).id == movedId) {
            actual = i;
            break;
        }
    }
    m_stepIndex = actual;
    refreshAll();
    m_list->setCurrentIndex(actual);
    m_panel->setStepIndex(actual);
    refreshCanvas();
}

void FunctionPage::showError(const QString &message) {
    m_status->setText(message);
    QMessageBox::information(this, QStringLiteral("提示"), message);
}
