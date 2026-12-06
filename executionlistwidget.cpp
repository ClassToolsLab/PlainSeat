/**
 * @file executionlistwidget.cpp
 * @brief 左侧「执行顺序」编辑列表实现。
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
#include "executionlistwidget.h"

#include "plainseatstore.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDropEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <functional>

using namespace plainseat;

namespace {
/// 支持内部拖动排序的列表：不自行移动行，而是把 (from, to) 交给宿主写回存储。
class ExecutionList : public QListWidget {
public:
    using QListWidget::QListWidget;
    std::function<void(int, int)> moveHandler;

protected:
    void dropEvent(QDropEvent *event) override {
        const int from = currentRow();
        if (from < 0 || !moveHandler) {
            event->ignore();
            return;
        }
        const QModelIndex index = indexAt(event->position().toPoint());
        int insertPos = count();
        if (index.isValid()) {
            insertPos = index.row();
            if (dropIndicatorPosition() == QAbstractItemView::BelowItem)
                insertPos += 1;
        }
        int to = insertPos > from ? insertPos - 1 : insertPos;
        to = qBound(0, to, count() - 1);
        event->acceptProposedAction();
        // 即使 to == from 也要通知宿主刷新：拖到空白处时 Qt 可能已移除源行，
        // 需要由宿主按存储重新刷新列表，避免步骤“消失”。
        moveHandler(from, to);
    }
};
} // namespace

ExecutionListWidget::ExecutionListWidget(PlainSeatStore *store, QWidget *parent)
    : QWidget(parent), m_store(store) {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(6);
    root->addWidget(new QLabel(QStringLiteral("执行顺序"), this));

    auto *addRow = new QHBoxLayout();
    auto *addSwitch = new QPushButton(QStringLiteral("+ 切换布局"), this);
    auto *addSwap = new QPushButton(QStringLiteral("+ 新增换座"), this);
    auto *addWeek = new QPushButton(QStringLiteral("+ 开启下一周"), this);
    addRow->addWidget(addSwitch);
    addRow->addWidget(addSwap);
    addRow->addWidget(addWeek);
    root->addLayout(addRow);

    auto *list = new ExecutionList(this);
    list->setDragDropMode(QAbstractItemView::InternalMove);
    list->setDefaultDropAction(Qt::MoveAction);
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    list->setSpacing(2);
    list->moveHandler = [this](int from, int to) {
        // 延后到事件循环，避免在视图自身的 drop 处理中重建列表。
        QTimer::singleShot(0, this, [this, from, to]() {
            emit moveStepRequested(from, to);
        });
    };
    m_list = list;
    root->addWidget(m_list, 1);

    auto *ops = new QHBoxLayout();
    m_upBtn = new QPushButton(QStringLiteral("上移"), this);
    m_downBtn = new QPushButton(QStringLiteral("下移"), this);
    m_duplicateBtn = new QPushButton(QStringLiteral("复制"), this);
    m_deleteBtn = new QPushButton(QStringLiteral("删除"), this);
    ops->addWidget(m_upBtn);
    ops->addWidget(m_downBtn);
    ops->addWidget(m_duplicateBtn);
    ops->addWidget(m_deleteBtn);
    root->addLayout(ops);

    connect(addSwitch, &QPushButton::clicked, this,
            [this]() { emit addStepRequested(static_cast<int>(StepKind::SwitchLayout)); });
    connect(addSwap, &QPushButton::clicked, this,
            [this]() { emit addStepRequested(static_cast<int>(StepKind::SwapSeats)); });
    connect(addWeek, &QPushButton::clicked, this,
            [this]() { emit addStepRequested(static_cast<int>(StepKind::StartWeek)); });
    connect(m_upBtn, &QPushButton::clicked, this, &ExecutionListWidget::moveUpRequested);
    connect(m_downBtn, &QPushButton::clicked, this, &ExecutionListWidget::moveDownRequested);
    connect(m_duplicateBtn, &QPushButton::clicked, this,
            &ExecutionListWidget::duplicateStepRequested);
    connect(m_deleteBtn, &QPushButton::clicked, this,
            &ExecutionListWidget::removeStepRequested);
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!m_loading)
            emit currentStepChanged(row);
    });

    refresh();
}

int ExecutionListWidget::currentIndex() const {
    return m_list->currentRow();
}

void ExecutionListWidget::setCurrentIndex(int index) {
    QSignalBlocker blocker(m_list);
    if (index >= 0 && index < m_list->count())
        m_list->setCurrentRow(index);
    else
        m_list->setCurrentRow(-1);
}

void ExecutionListWidget::refresh() {
    if (!m_store)
        return;
    m_failures = m_store->stepFailures();
    m_weekProblems = m_store->weekProblems();
    const int keep = m_list->currentRow();
    m_loading = true;
    {
        QSignalBlocker blocker(m_list);
        m_list->clear();
        for (int i = 0; i < m_store->solution().steps.size(); ++i) {
            const Step &step = m_store->solution().steps.at(i);
            auto *item = new QListWidgetItem(m_list);
            item->setSizeHint(QSize(0, step.kind == StepKind::StartWeek
                                            ? 32
                                            : (step.kind == StepKind::SwitchLayout ? 42 : 38)));
            m_list->addItem(item);
            m_list->setItemWidget(item, makeRowWidget(i));
        }
        if (keep >= 0 && keep < m_list->count())
            m_list->setCurrentRow(keep);
        else if (m_list->count() > 0)
            m_list->setCurrentRow(0);
    }
    m_loading = false;
}

QWidget *ExecutionListWidget::makeRowWidget(int index) {
    const Step &step = m_store->solution().steps.at(index);
    auto *row = new QWidget(m_list);
    auto *h = new QHBoxLayout(row);
    h->setContentsMargins(4, 3, 4, 3);
    h->setSpacing(6);
    // 小标题在参数左侧；周次/类型等完整说明放到 tooltip。
    row->setToolTip(labelForStep(index));
    // 自身出错显示 ✕；受前面错误牵连而被禁用显示 ?。
    if (m_failures.contains(index)) {
        const PlainSeatProblem problem = m_failures.value(index);
        auto *err = new QLabel(
            problem.ownError ? QStringLiteral("✕") : QStringLiteral("?"), row);
        err->setStyleSheet(QStringLiteral("color:#D9534F; font-weight:bold;"));
        err->setToolTip((problem.ownError ? QStringLiteral("错误：")
                                          : QStringLiteral("不可用：")) +
                        problem.reason);
        h->addWidget(err);
    }

    auto selectRow = [this, index]() { m_list->setCurrentRow(index); };
    auto addCaption = [row, h](const QString &text) {
        auto *caption = new QLabel(text, row);
        caption->setStyleSheet(QStringLiteral("color:#6B7280; font-size:11px;"));
        h->addWidget(caption);
    };

    if (step.kind == StepKind::SwitchLayout) {
        addCaption(step.temporary ? QStringLiteral("临时层") : QStringLiteral("组合"));
        auto *combo = new QComboBox(row);
        // 临时层不进入布局下拉；临时步骤只显示自己的布局名（下拉禁用）。
        QSet<QString> tempLayoutIds;
        for (const Step &s : m_store->solution().steps)
            if (s.temporary && !s.layoutId.isEmpty())
                tempLayoutIds.insert(s.layoutId);
        // 名称以「临时层」开头的完整布局同样视为临时层（兼容历史残留）。
        for (const FullLayout &layout : m_store->fullLayouts())
            if (layout.name.startsWith(QStringLiteral("临时层")))
                tempLayoutIds.insert(layout.id);
        for (const FullLayout &layout : m_store->fullLayouts()) {
            if (tempLayoutIds.contains(layout.id) && layout.id != step.layoutId)
                continue;
            combo->addItem(layout.name, layout.id);
        }
        const int current = combo->findData(step.layoutId);
        if (current >= 0) {
            QSignalBlocker blocker(combo);
            combo->setCurrentIndex(current);
        }
        // 临时层的布局由画布编辑，不允许在这里改引用。
        combo->setEnabled(!step.temporary);
        h->addWidget(combo, 1);

        auto *check = new QCheckBox(QStringLiteral("应用到人员"), row);
        check->setToolTip(QStringLiteral("勾选：套用完整布局中的人员位置；"
                                         "不勾：只切小组位置，组内人员按目标位点重新排列。"));
        check->setChecked(step.applyMembers);
        h->addWidget(check);

        connect(combo, &QComboBox::activated, this, [selectRow](int) { selectRow(); });
        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, index, combo](int) {
                    if (m_loading)
                        return;
                    const QString id = combo->currentData().toString();
                    QTimer::singleShot(0, this, [this, index, id]() {
                        Step *s = m_store->stepAt(index);
                        if (!s || s->kind != StepKind::SwitchLayout || s->layoutId == id)
                            return;
                        s->layoutId = id;
                        m_store->commitSolution();
                        emit stepParamsChanged();
                    });
                });
        connect(check, &QCheckBox::toggled, this, [this, index, selectRow](bool on) {
            if (m_loading)
                return;
            selectRow();
            QTimer::singleShot(0, this, [this, index, on]() {
                Step *s = m_store->stepAt(index);
                if (!s || s->kind != StepKind::SwitchLayout || s->applyMembers == on)
                    return;
                s->applyMembers = on;
                m_store->commitSolution();
                emit stepParamsChanged();
            });
        });
    } else if (step.kind == StepKind::SwapSeats) {
        addCaption(QStringLiteral("连线换座"));
        auto *combo = new QComboBox(row);
        if (m_store->connections().isEmpty())
            combo->addItem(QStringLiteral("（未选择连线）"), QString());
        for (const ConnectionRecord &connection : m_store->connections())
            combo->addItem(connection.name, connection.id);
        const int current = combo->findData(step.connectionId);
        if (current >= 0) {
            QSignalBlocker blocker(combo);
            combo->setCurrentIndex(current);
        }
        h->addWidget(combo, 1);

        connect(combo, &QComboBox::activated, this, [selectRow](int) { selectRow(); });
        connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, index, combo](int) {
                    if (m_loading)
                        return;
                    const QString id = combo->currentData().toString();
                    QTimer::singleShot(0, this, [this, index, id]() {
                        if (id.isEmpty())
                            return;
                        Step *s = m_store->stepAt(index);
                        const ConnectionRecord *connection = m_store->connection(id);
                        if (!s || !connection || s->kind != StepKind::SwapSeats)
                            return;
                        s->connectionId = id;
                        m_store->commitSolution();
                        emit stepParamsChanged();
                    });
                });
    } else {
        // 开启下一周没有参数，保留一行标题用于区分周块。
        auto *label = new QLabel(labelForStep(index), row);
        label->setStyleSheet(QStringLiteral("font-weight:600; color:#374151;"));
        h->addWidget(label);
        // 该周不可用（本周出错，或此前错误未清除）时在标题后显示错误标记。
        int stepWeek = -1;
        for (const WeekBlock &block : m_store->weekBlocks())
            if (index >= block.startStep && index <= block.endStep) {
                stepWeek = block.week;
                break;
            }
        if (stepWeek >= 0 && m_weekProblems.contains(stepWeek)) {
            const PlainSeatProblem problem = m_weekProblems.value(stepWeek);
            auto *badge = new QLabel(
                problem.ownError ? QStringLiteral("错误：不可用")
                                 : QStringLiteral("? 不可用"),
                row);
            badge->setStyleSheet(
                QStringLiteral("color:#D9534F; font-weight:bold; font-size:11px;"));
            badge->setToolTip(problem.reason);
            h->addWidget(badge);
        }
        h->addStretch(1);
    }
    return row;
}

QString ExecutionListWidget::labelForStep(int index) const {
    const QList<Step> &steps = m_store->solution().steps;
    if (index < 0 || index >= steps.size())
        return QString();
    const Step &step = steps.at(index);

    // 找到该步骤所属的周次。
    int week = -1;
    for (const WeekBlock &block : m_store->weekBlocks())
        if (index >= block.startStep && index <= block.endStep) {
            week = block.week;
            break;
        }
    QString prefix = week >= 0 ? QStringLiteral("第%1周｜").arg(week + 1)
                               : QStringLiteral("未分周｜");

    switch (step.kind) {
    case StepKind::StartWeek:
        return QStringLiteral("━━ 开启下一周（%1）").arg(
            week >= 0 ? QStringLiteral("第%1周").arg(week + 1) : QStringLiteral("未分周"));
    case StepKind::SwitchLayout: {
        const FullLayout *layout = findFullLayout(m_store->fullLayouts(), step.layoutId);
        return prefix + (step.temporary ? QStringLiteral("临时层「%1」")
                                        : QStringLiteral("组合「%1」"))
                            .arg(layout ? layout->name : QStringLiteral("完整布局缺失"));
    }
    case StepKind::SwapSeats: {
        const ConnectionRecord *connection = m_store->connection(step.connectionId);
        return prefix + QStringLiteral("连线换座「%1」")
                            .arg(connection ? connection->name
                                            : QStringLiteral("请选择或新建连线"));
    }
    }
    return prefix;
}
