/**
 * @file recordpropertypanel.cpp
 * @brief 右侧属性面板实现。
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
#include "recordpropertypanel.h"

#include "classroomlayouteditor.h"
#include "plainseatstore.h"

#include <QComboBox>
#include <QCheckBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

using namespace plainseat;

RecordPropertyPanel::RecordPropertyPanel(PlainSeatStore *store, QWidget *parent)
    : QWidget(parent), m_store(store) {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(6);

    m_stack = new QStackedWidget(this);
    m_stepPage = buildStepPage();
    m_editorPage = buildEditorPage();
    m_stack->addWidget(m_stepPage);
    m_stack->addWidget(m_editorPage);
    root->addWidget(m_stack, 1);

    if (m_store) {
        connect(m_store, &PlainSeatStore::dataChanged, this,
                &RecordPropertyPanel::scheduleRefresh);
        connect(m_store, &PlainSeatStore::solutionChanged, this,
                &RecordPropertyPanel::scheduleRefresh);
    }
    refresh();
}

void RecordPropertyPanel::scheduleRefresh() {
    if (m_refreshPending)
        return;
    m_refreshPending = true;
    QTimer::singleShot(0, this, [this]() {
        m_refreshPending = false;
        refresh();
    });
}

QWidget *RecordPropertyPanel::buildStepPage() {
    auto *page = new QWidget(this);
    auto *root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(6);
    m_stepRoot = root;

    m_stepTitle = new QLabel(page);
    QFont titleFont = m_stepTitle->font();
    titleFont.setBold(true);
    m_stepTitle->setFont(titleFont);
    root->addWidget(m_stepTitle);

    m_stepDetail = new QLabel(page);
    m_stepDetail->setWordWrap(true);
    m_stepDetail->setStyleSheet(QStringLiteral("color:#6B7280;"));
    root->addWidget(m_stepDetail);

    // 组合步骤：完整布局属性；小组与人员位置在中间画布上拖动编辑。
    m_fullBox = new QGroupBox(QStringLiteral("完整布局"), page);
    auto *fullLayoutBox = new QVBoxLayout(m_fullBox);
    fullLayoutBox->addWidget(new QLabel(QStringLiteral("位置布局（仅位点）"), m_fullBox));
    m_fullPositionCombo = new QComboBox(m_fullBox);
    fullLayoutBox->addWidget(m_fullPositionCombo);
    m_applyMembersCheck = new QCheckBox(QStringLiteral("应用到人员位置"), m_fullBox);
    m_applyMembersCheck->setToolTip(
        QStringLiteral("勾选：套用完整布局中的人员位置；不勾：只切小组位置，组内人员重新排列。"));
    // 右侧边栏不再展示该选项，是否应用到人员由执行顺序行内复选框控制。
    m_applyMembersCheck->setVisible(false);
    auto *fullHint = new QLabel(
        QStringLiteral("小组与人员位置直接在中间画布拖动编辑，会保存到该完整布局。"),
        m_fullBox);
    fullHint->setWordWrap(true);
    fullHint->setStyleSheet(QStringLiteral("color:#6B7280;"));
    fullLayoutBox->addWidget(fullHint);

    // 临时层专用：持久化为普通组合。
    m_persistBtn = new QPushButton(QStringLiteral("持久化为普通组合"), m_fullBox);
    m_persistBtn->setToolTip(
        QStringLiteral("把该临时层转为普通组合步骤，保留在该周并长期生效。"));
    m_persistBtn->setVisible(false);
    fullLayoutBox->addWidget(m_persistBtn);
    root->addWidget(m_fullBox);

    // 连线选择已由执行顺序列表的行内下拉承担；这里仅保留隐藏的联动控件。
    m_connectionCombo = new QComboBox(page);
    m_connectionCombo->setVisible(false);

    // 所选连线记录（换座方法）自身的属性。
    m_connectionBox = new QGroupBox(QStringLiteral("换座方法（连线记录）"), page);
    auto *connectionLayout = new QVBoxLayout(m_connectionBox);
    auto *endpointRow = new QHBoxLayout();
    endpointRow->addWidget(new QLabel(QStringLiteral("起始布局（要求）"), m_connectionBox));
    m_fromCombo = new QComboBox(m_connectionBox);
    endpointRow->addWidget(m_fromCombo, 1);
    endpointRow->addWidget(new QLabel(QStringLiteral("→"), m_connectionBox));
    m_toCombo = new QComboBox(m_connectionBox);
    endpointRow->addWidget(m_toCombo, 1);
    connectionLayout->addLayout(endpointRow);
    m_connectionSummary = new QLabel(m_connectionBox);
    m_connectionSummary->setWordWrap(true);
    connectionLayout->addWidget(m_connectionSummary);
    root->addWidget(m_connectionBox);

    // 名称与记录操作。
    m_nameRow = new QWidget(page);
    auto *nameRow = new QHBoxLayout(m_nameRow);
    nameRow->setContentsMargins(0, 0, 0, 0);
    m_nameEdit = new QLineEdit(m_nameRow);
    m_nameEdit->setPlaceholderText(QStringLiteral("记录名称"));
    auto *renameBtn = new QPushButton(QStringLiteral("改名"), m_nameRow);
    nameRow->addWidget(m_nameEdit, 1);
    nameRow->addWidget(renameBtn);
    root->addWidget(m_nameRow);

    m_opsRow = new QWidget(page);
    auto *ops = new QHBoxLayout(m_opsRow);
    ops->setContentsMargins(0, 0, 0, 0);
    m_newLayoutBtn = new QPushButton(QStringLiteral("新建布局"), m_opsRow);
    m_newConnectionBtn = new QPushButton(QStringLiteral("新建连线"), m_opsRow);
    m_editPositionBtn = new QPushButton(QStringLiteral("编辑位置布局"), m_opsRow);
    m_deleteBtn = new QPushButton(QStringLiteral("删除记录"), m_opsRow);
    ops->addWidget(m_newLayoutBtn);
    ops->addWidget(m_newConnectionBtn);
    ops->addWidget(m_editPositionBtn);
    ops->addWidget(m_deleteBtn);
    root->addWidget(m_opsRow);

    // 记录库：仅在未选中执行项时展示。
    m_libraryBox = new QWidget(page);
    auto *libraryLayout = new QVBoxLayout(m_libraryBox);
    libraryLayout->setContentsMargins(0, 0, 0, 0);
    libraryLayout->addWidget(new QLabel(QStringLiteral("位置布局（仅位点，点击编辑）"),
                                        m_libraryBox));
    m_layoutList = new QListWidget(m_libraryBox);
    m_layoutList->setMaximumHeight(80);
    libraryLayout->addWidget(m_layoutList);
    libraryLayout->addWidget(new QLabel(QStringLiteral("完整布局（组合用）"), m_libraryBox));
    m_fullLayoutList = new QListWidget(m_libraryBox);
    m_fullLayoutList->setMaximumHeight(80);
    libraryLayout->addWidget(m_fullLayoutList);
    libraryLayout->addWidget(new QLabel(QStringLiteral("连线（换座用）"), m_libraryBox));
    m_connectionList = new QListWidget(m_libraryBox);
    m_connectionList->setMaximumHeight(80);
    libraryLayout->addWidget(m_connectionList);
    root->addWidget(m_libraryBox);
    root->addStretch(1);

    connect(m_connectionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { onConnectionComboChanged(); });
    connect(m_fromCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { onFromLayoutChanged(); });
    connect(m_toCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { onToLayoutChanged(); });
    connect(renameBtn, &QPushButton::clicked, this, &RecordPropertyPanel::onRenameRecord);
    connect(m_newLayoutBtn, &QPushButton::clicked, this, &RecordPropertyPanel::onNewLayout);
    connect(m_newConnectionBtn, &QPushButton::clicked, this,
            &RecordPropertyPanel::onNewConnection);
    connect(m_fullPositionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { onFullPositionChanged(); });
    connect(m_applyMembersCheck, &QCheckBox::toggled, this,
            &RecordPropertyPanel::onApplyMembersToggled);
    connect(m_editPositionBtn, &QPushButton::clicked, this,
            &RecordPropertyPanel::onEditPositionLayout);
    connect(m_deleteBtn, &QPushButton::clicked, this, &RecordPropertyPanel::onRemoveRecord);
    connect(m_persistBtn, &QPushButton::clicked, this,
            &RecordPropertyPanel::onPersistTemporary);
    connect(m_layoutList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (item)
            showPositionLayoutEditor(item->data(Qt::UserRole).toString());
    });
    connect(m_layoutList, &QListWidget::currentRowChanged, this, [this](int) {
        if (m_loading)
            return;
        if (QListWidgetItem *item = m_layoutList->currentItem())
            m_nameEdit->setText(item->text());
    });
    connect(m_connectionList, &QListWidget::currentRowChanged, this, [this](int) {
        if (m_loading)
            return;
        if (QListWidgetItem *item = m_connectionList->currentItem())
            m_nameEdit->setText(item->text());
    });
    return page;
}

QWidget *RecordPropertyPanel::buildEditorPage() {
    auto *page = new QWidget(this);
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    auto *back = new QPushButton(QStringLiteral("← 返回"), page);
    v->addWidget(back);
    connect(back, &QPushButton::clicked, this, &RecordPropertyPanel::onBackToRecords);

    m_editorHost = new QWidget(page);
    auto *host = new QVBoxLayout(m_editorHost);
    host->setContentsMargins(0, 0, 0, 0);
    v->addWidget(m_editorHost, 1);
    return page;
}

void RecordPropertyPanel::setLayoutEditorWidget(QWidget *editor) {
    if (!m_editorHost || !editor)
        return;
    if (auto *layout = qobject_cast<QVBoxLayout *>(m_editorHost->layout()))
        layout->addWidget(editor);
    m_layoutEditor = editor;
}

void RecordPropertyPanel::showPositionLayoutEditor(const QString &layoutId) {
    if (layoutId.isEmpty())
        return;
    m_editingPositionLayout = true;
    if (auto *editor = qobject_cast<ClassroomLayoutEditor *>(m_layoutEditor)) {
        editor->setClassroomId(layoutId);
        editor->refresh();
    }
    if (m_stack)
        m_stack->setCurrentIndex(1);
}

void RecordPropertyPanel::onEditPositionLayout() {
    const Step *step = m_store ? m_store->stepAt(m_stepIndex) : nullptr;
    if (step && step->kind == StepKind::SwitchLayout) {
        if (const FullLayout *f = m_store->fullLayout(step->layoutId))
            showPositionLayoutEditor(f->positionLayoutId);
        return;
    }
    if (step && step->kind == StepKind::SwapSeats) {
        if (const ConnectionRecord *connection = m_store->connection(step->connectionId))
            showPositionLayoutEditor(connection->fromLayoutId);
        return;
    }
    if (!step && m_layoutList && m_layoutList->currentItem())
        showPositionLayoutEditor(m_layoutList->currentItem()->data(Qt::UserRole).toString());
}

void RecordPropertyPanel::onBackToRecords() {
    m_editingPositionLayout = false;
    if (m_stack)
        m_stack->setCurrentIndex(0);
    refreshStepPage();
}

void RecordPropertyPanel::setStepIndex(int index) {
    m_stepIndex = index;
    m_editingPositionLayout = false;
    refresh();
}

void RecordPropertyPanel::refresh() {
    refreshStepPage();
}

void RecordPropertyPanel::refreshLists() {
    if (!m_store)
        return;
    m_loading = true;
    {
        QSignalBlocker blocker(m_layoutList);
        m_layoutList->clear();
        for (const ClassroomLayout &layout : m_store->classroomLayouts()) {
            auto *item = new QListWidgetItem(layout.name, m_layoutList);
            item->setData(Qt::UserRole, layout.id);
        }
    }
    {
        QSignalBlocker blocker(m_fullLayoutList);
        m_fullLayoutList->clear();
        // 临时层不出现在「完整布局」记录列表中。
        QSet<QString> tempLayoutIds;
        for (const Step &s : m_store->solution().steps)
            if (s.temporary && !s.layoutId.isEmpty())
                tempLayoutIds.insert(s.layoutId);
        for (const FullLayout &layout : m_store->fullLayouts())
            if (layout.name.startsWith(QStringLiteral("临时层")))
                tempLayoutIds.insert(layout.id);
        for (const FullLayout &layout : m_store->fullLayouts()) {
            if (tempLayoutIds.contains(layout.id))
                continue;
            auto *item = new QListWidgetItem(layout.name, m_fullLayoutList);
            item->setData(Qt::UserRole, layout.id);
        }
    }
    {
        QSignalBlocker blocker(m_connectionList);
        m_connectionList->clear();
        for (const ConnectionRecord &connection : m_store->connections()) {
            auto *item = new QListWidgetItem(connection.name, m_connectionList);
            item->setData(Qt::UserRole, connection.id);
        }
    }
    m_loading = false;
}

void RecordPropertyPanel::setRecordControlsVisible(bool visible) {
    if (m_nameRow)
        m_nameRow->setVisible(visible);
    if (m_opsRow)
        m_opsRow->setVisible(visible);
}

void RecordPropertyPanel::refreshStepPage() {
    if (!m_store || m_editingPositionLayout)
        return;
    refreshLists();

    const Step *step = m_store->stepAt(m_stepIndex);
    if (!step) {
        m_stepTitle->setText(QStringLiteral("未选择执行项"));
        m_stepDetail->setText(
            QStringLiteral("位置布局（仅位点）供连线使用；完整布局（含小组/人员）供组合使用。"
                           "双击位置布局可编辑位点。"));
        if (m_fullBox)
            m_fullBox->setVisible(false);
        m_connectionBox->setVisible(false);
        if (m_funcBox)
            m_funcBox->setVisible(false);
        if (m_stepRoot) {
            const int index = m_stepRoot->indexOf(m_libraryBox);
            if (index >= 0) {
                m_stepRoot->insertWidget(index, m_nameRow);
                m_stepRoot->insertWidget(index + 1, m_opsRow);
            }
        }
        setRecordControlsVisible(true);
        if (m_newLayoutBtn) {
            m_newLayoutBtn->setVisible(true);
            m_newLayoutBtn->setText(QStringLiteral("新建位置布局"));
        }
        if (m_newConnectionBtn)
            m_newConnectionBtn->setVisible(true);
        if (m_editPositionBtn) {
            m_editPositionBtn->setVisible(true);
            m_editPositionBtn->setText(QStringLiteral("编辑选中的位置布局"));
        }
        if (m_deleteBtn)
            m_deleteBtn->setText(QStringLiteral("删除记录"));
        if (m_libraryBox)
            m_libraryBox->setVisible(true);
        m_nameEdit->clear();
        if (m_stack)
            m_stack->setCurrentIndex(0);
        return;
    }
    if (m_libraryBox)
        m_libraryBox->setVisible(false);

    m_stepTitle->setText(step->temporary ? QStringLiteral("临时层（组合）")
                                         : stepKindName(step->kind));

    if (step->kind == StepKind::SwitchLayout) {
        const FullLayout *full = m_store->fullLayout(step->layoutId);
        m_stepDetail->setText(
            step->temporary
                ? QStringLiteral("临时层：在本周最后生效。拖动中间画布修改，可持久化为普通组合。")
                : QStringLiteral("组合：套用该完整布局的位置布局、小组与人员位置。"));
        if (m_fullBox)
            m_fullBox->setVisible(true);
        m_connectionBox->setVisible(false);
        if (m_funcBox)
            m_funcBox->setVisible(false);
        if (auto *fullLayout = qobject_cast<QVBoxLayout *>(m_fullBox->layout()))
            fullLayout->insertWidget(0, m_nameRow);
        // 新建完整布局 / 编辑位置布局 / 删除完整布局 放在分组下方。
        if (m_stepRoot && m_opsRow && m_fullBox)
            m_stepRoot->insertWidget(m_stepRoot->indexOf(m_fullBox) + 1, m_opsRow);
        setRecordControlsVisible(true);
        if (m_newLayoutBtn) {
            m_newLayoutBtn->setVisible(true);
            m_newLayoutBtn->setText(QStringLiteral("新建完整布局"));
        }
        if (m_newConnectionBtn)
            m_newConnectionBtn->setVisible(false);
        if (m_editPositionBtn) {
            m_editPositionBtn->setVisible(full != nullptr);
            m_editPositionBtn->setText(QStringLiteral("编辑位置布局"));
        }
        if (m_deleteBtn)
            m_deleteBtn->setText(QStringLiteral("删除完整布局"));
        if (m_persistBtn)
            m_persistBtn->setVisible(step->temporary);
        m_nameEdit->setText(full ? full->name : QString());
        // 临时层的名称由系统按周次自动维护，不允许用户改名。
        if (m_nameRow)
            m_nameRow->setVisible(!step->temporary);

        m_loading = true;
        {
            QSignalBlocker blocker(m_fullPositionCombo);
            m_fullPositionCombo->clear();
            for (const ClassroomLayout &layout : m_store->classroomLayouts())
                m_fullPositionCombo->addItem(layout.name, layout.id);
            if (full) {
                const int row = m_fullPositionCombo->findData(full->positionLayoutId);
                if (row >= 0)
                    m_fullPositionCombo->setCurrentIndex(row);
            }
        }
        if (m_applyMembersCheck) {
            const QSignalBlocker blocker(m_applyMembersCheck);
            m_applyMembersCheck->setChecked(step->applyMembers);
        }
        m_loading = false;
        if (m_stack)
            m_stack->setCurrentIndex(0);
        return;
    }

    if (m_fullBox)
        m_fullBox->setVisible(false);

    if (step->kind == StepKind::StartWeek) {
        int week = -1;
        for (const WeekBlock &block : m_store->weekBlocks())
            if (m_stepIndex >= block.startStep && m_stepIndex <= block.endStep)
                week = block.week;
        int start = -1;
        int end = -1;
        for (const WeekBlock &block : m_store->weekBlocks()) {
            if (block.week != week)
                continue;
            start = block.startStep + 1;
            end = block.endStep + 1;
        }
        m_stepDetail->setText(
            QStringLiteral("第 %1 周（步骤 %2-%3）。执行「下一周」时会运行该块内全部函数。")
                .arg(week + 1)
                .arg(start)
                .arg(end));
        m_connectionBox->setVisible(false);
        if (m_funcBox)
            m_funcBox->setVisible(false);
        setRecordControlsVisible(false);
        return;
    }

    // 连线换座：函数参数（选择连线）+ 该连线记录自身的属性。
    m_connectionBox->setVisible(true);
    if (m_funcBox)
        m_funcBox->setVisible(true);
    if (auto *connectionLayout = qobject_cast<QVBoxLayout *>(m_connectionBox->layout())) {
        connectionLayout->insertWidget(0, m_nameRow);
    }
    // 新建连线 / 编辑连线起始布局 / 删除连线 放在分组下方，而不是嵌在分组里。
    if (m_stepRoot && m_opsRow && m_connectionBox)
        m_stepRoot->insertWidget(m_stepRoot->indexOf(m_connectionBox) + 1, m_opsRow);
    setRecordControlsVisible(true);
    if (m_newLayoutBtn)
        m_newLayoutBtn->setVisible(false);
    if (m_newConnectionBtn)
        m_newConnectionBtn->setVisible(true);
    if (m_editPositionBtn) {
        m_editPositionBtn->setVisible(true);
        m_editPositionBtn->setText(QStringLiteral("编辑连线起始布局"));
    }
    if (m_deleteBtn)
        m_deleteBtn->setText(QStringLiteral("删除连线"));

    m_loading = true;
    {
        QSignalBlocker blocker(m_connectionCombo);
        m_connectionCombo->clear();
        for (const ConnectionRecord &connection : m_store->connections())
            m_connectionCombo->addItem(connection.name, connection.id);
    }
    {
        QSignalBlocker blocker(m_fromCombo);
        m_fromCombo->clear();
        QSignalBlocker blocker2(m_toCombo);
        m_toCombo->clear();
        for (const ClassroomLayout &layout : m_store->classroomLayouts()) {
            m_fromCombo->addItem(layout.name, layout.id);
            m_toCombo->addItem(layout.name, layout.id);
        }
    }

    const ConnectionRecord *connection = m_store->connection(step->connectionId);
    const int row = m_connectionCombo->findData(step->connectionId);
    if (row >= 0) {
        QSignalBlocker blocker(m_connectionCombo);
        m_connectionCombo->setCurrentIndex(row);
    }
    if (connection) {
        const int fromRow = m_fromCombo->findData(connection->fromLayoutId);
        if (fromRow >= 0) {
            QSignalBlocker blocker(m_fromCombo);
            m_fromCombo->setCurrentIndex(fromRow);
        }
        const int toRow = m_toCombo->findData(connection->toLayoutId);
        if (toRow >= 0) {
            QSignalBlocker blocker(m_toCombo);
            m_toCombo->setCurrentIndex(toRow);
        }
        const ClassroomLayout *from = m_store->classroomLayout(connection->fromLayoutId);
        const ClassroomLayout *to = m_store->classroomLayout(connection->toLayoutId);
        const int total = from ? from->positions.size() : 0;
        m_connectionSummary->setText(
            QStringLiteral("已连 %1 / %2。目标布局位点数：%3。")
                .arg(connection->edges.size())
                .arg(total)
                .arg(to ? to->positions.size() : 0));
        m_nameEdit->setText(connection->name);
        m_stepDetail->setText(QStringLiteral("连线换座：要求当前布局为「%1」，换到「%2」。")
                                  .arg(from ? from->name : QStringLiteral("缺失"),
                                       to ? to->name : QStringLiteral("缺失")));
    } else {
        m_connectionSummary->setText(QStringLiteral("连线记录缺失"));
        m_nameEdit->clear();
        m_stepDetail->setText(QStringLiteral("引用的连线不存在，请重新选择或新建。"));
    }
    m_loading = false;
}

void RecordPropertyPanel::onConnectionComboChanged() {
    if (m_loading || !m_store)
        return;
    Step *step = m_store->stepAt(m_stepIndex);
    if (!step || step->kind != StepKind::SwapSeats)
        return;
    const QString id = m_connectionCombo->currentData().toString();
    const ConnectionRecord *connection = m_store->connection(id);
    if (!connection)
        return;
    step->connectionId = id;
    m_store->commitSolution();
    refresh();
    emit recordsChanged();
}

void RecordPropertyPanel::onFromLayoutChanged() {
    if (m_loading || !m_store)
        return;
    Step *step = m_store->stepAt(m_stepIndex);
    if (!step || step->kind != StepKind::SwapSeats)
        return;
    const QString from = m_fromCombo->currentData().toString();
    const QString to = m_toCombo->currentData().toString();
    if (!m_store->setConnectionEndpoints(step->connectionId, from, to))
        return;
    m_store->commitSolution();
    refresh();
    emit recordsChanged();
}

void RecordPropertyPanel::onToLayoutChanged() {
    onFromLayoutChanged();
}

void RecordPropertyPanel::onFullPositionChanged() {
    if (m_loading || !m_store)
        return;
    Step *step = m_store->stepAt(m_stepIndex);
    if (!step || step->kind != StepKind::SwitchLayout)
        return;
    const QString positionId = m_fullPositionCombo->currentData().toString();
    QString error;
    if (!m_store->setFullLayoutPositionLayout(step->layoutId, positionId, &error)) {
        QMessageBox::information(this, QStringLiteral("提示"), error);
        return;
    }
    refresh();
    emit recordsChanged();
}

void RecordPropertyPanel::onApplyMembersToggled(bool on) {
    if (m_loading || !m_store)
        return;
    Step *step = m_store->stepAt(m_stepIndex);
    if (!step || step->kind != StepKind::SwitchLayout || step->applyMembers == on)
        return;
    step->applyMembers = on;
    m_store->commitSolution();
    emit recordsChanged();
}

void RecordPropertyPanel::onRenameRecord() {
    if (!m_store)
        return;
    const QString name = m_nameEdit->text().trimmed();
    if (name.isEmpty())
        return;
    const Step *step = m_store->stepAt(m_stepIndex);
    // 临时层名称由系统按周次维护，禁止改名。
    if (step && step->temporary)
        return;
    QString error;
    if (step && step->kind == StepKind::SwitchLayout) {
        m_store->renameFullLayout(step->layoutId, name, &error);
    } else if (step && step->kind == StepKind::SwapSeats) {
        m_store->renameConnection(step->connectionId, name, &error);
    } else if (!step && m_layoutList->currentRow() >= 0) {
        m_store->renameClassroomLayout(
            m_layoutList->currentItem()->data(Qt::UserRole).toString(), name, &error);
    } else if (!step && m_fullLayoutList->currentRow() >= 0) {
        m_store->renameFullLayout(
            m_fullLayoutList->currentItem()->data(Qt::UserRole).toString(), name, &error);
    } else if (!step && m_connectionList->currentRow() >= 0) {
        m_store->renameConnection(
            m_connectionList->currentItem()->data(Qt::UserRole).toString(), name, &error);
    }
    if (!error.isEmpty())
        QMessageBox::information(this, QStringLiteral("提示"), error);
    refresh();
    emit recordsChanged();
}

void RecordPropertyPanel::onNewLayout() {
    if (!m_store)
        return;
    const Step *step = m_store->stepAt(m_stepIndex);
    if (step && step->kind == StepKind::SwitchLayout) {
        FullLayout *layout = m_store->createFullLayout(QString());
        if (!layout)
            return;
        Step *editable = m_store->stepAt(m_stepIndex);
        editable->layoutId = layout->id;
        m_store->commitSolution();
    } else if (!step) {
        m_store->createClassroomLayout(QString());
    }
    refresh();
    emit recordsChanged();
}

void RecordPropertyPanel::onNewConnection() {
    if (!m_store)
        return;
    QString error;
    ConnectionRecord *connection =
        m_store->createConnection(
            QStringLiteral("连线%1").arg(m_store->connections().size() + 1), &error);
    if (!connection) {
        QMessageBox::information(this, QStringLiteral("提示"), error);
        return;
    }
    if (Step *step = m_store->stepAt(m_stepIndex)) {
        if (step->kind == StepKind::SwapSeats) {
            step->connectionId = connection->id;
            m_store->commitSolution();
        }
    }
    refresh();
    emit recordsChanged();
}

void RecordPropertyPanel::onPersistTemporary() {
    if (!m_store)
        return;
    QString error;
    if (!m_store->persistTemporaryStep(m_stepIndex, &error)) {
        QMessageBox::information(this, QStringLiteral("提示"), error);
        return;
    }
    refresh();
    emit recordsChanged();
}

void RecordPropertyPanel::onRemoveRecord() {
    if (!m_store)
        return;
    QString error;
    const Step *step = m_store->stepAt(m_stepIndex);

    auto fullLayoutName = [this](const QString &id) -> QString {
        for (const FullLayout &f : m_store->fullLayouts())
            if (f.id == id)
                return f.name;
        return id;
    };

    if (step && step->kind == StepKind::SwitchLayout) {
        const QString removing = step->layoutId;
        const QString name = fullLayoutName(removing);
        const QStringList refs = m_store->fullLayoutReferences(removing);

        // 找一个可替换的其它完整布局（删除后当前方案的引用步骤改为它）。
        QString fallbackId;
        QString fallbackName;
        for (const FullLayout &f : m_store->fullLayouts()) {
            if (f.id != removing) {
                fallbackId = f.id;
                fallbackName = f.name;
                break;
            }
        }

        QString message;
        if (!refs.isEmpty()) {
            message = QStringLiteral("完整布局「%1」被以下位置引用：\n· %2")
                          .arg(name, refs.join(QStringLiteral("\n· ")));
            if (!fallbackId.isEmpty())
                message += QStringLiteral(
                               "\n\n删除后，当前方案中引用它的步骤将改用「%1」。是否继续？")
                               .arg(fallbackName);
            else
                message += QStringLiteral("\n\n至少需要保留一个完整布局，请先新建一份。");
        } else {
            message = QStringLiteral("确定删除完整布局「%1」吗？").arg(name);
        }
        if (QMessageBox::question(this, QStringLiteral("删除完整布局"), message,
                                  QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No) != QMessageBox::Yes)
            return;
        if (!refs.isEmpty() && fallbackId.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("提示"),
                                     QStringLiteral("至少需要保留一个完整布局，请先新建一份。"));
            return;
        }
        if (m_store->fullLayoutReferencedByOtherSolutions(removing)) {
            QMessageBox::information(
                this, QStringLiteral("提示"),
                QStringLiteral("该完整布局还被其他解决方案引用，请先切换到对应方案处理。"));
            return;
        }
        if (!refs.isEmpty()) {
            for (Step &s : m_store->solution().steps)
                if (s.kind == StepKind::SwitchLayout && s.layoutId == removing)
                    s.layoutId = fallbackId;
            m_store->commitSolution();
        }
        m_store->removeFullLayout(removing, &error);
    } else if (step && step->kind == StepKind::SwapSeats) {
        const QString removing = step->connectionId;
        QString name = removing;
        for (const ConnectionRecord &c : m_store->connections())
            if (c.id == removing) {
                name = c.name;
                break;
            }
        const QStringList refs = m_store->connectionReferences(removing);
        // 找一个可替换的其它连线（删除后当前方案的引用步骤改为它）。
        QString fallbackId;
        QString fallbackName;
        for (const ConnectionRecord &c : m_store->connections()) {
            if (c.id != removing) {
                fallbackId = c.id;
                fallbackName = c.name;
                break;
            }
        }
        QString message;
        if (!refs.isEmpty()) {
            message = QStringLiteral("连线「%1」被以下位置引用：\n· %2")
                          .arg(name, refs.join(QStringLiteral("\n· ")));
            if (!fallbackId.isEmpty())
                message += QStringLiteral(
                               "\n\n删除后，当前方案中引用它的步骤将改用「%1」。是否继续？")
                               .arg(fallbackName);
            else
                message += QStringLiteral("\n\n至少需要保留一条连线，请先新建一条。");
        } else {
            message = QStringLiteral("确定删除连线「%1」吗？").arg(name);
        }
        if (QMessageBox::question(this, QStringLiteral("删除连线"), message,
                                  QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No) != QMessageBox::Yes)
            return;
        if (!refs.isEmpty() && fallbackId.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("提示"),
                                     QStringLiteral("至少需要保留一条连线，请先新建一条。"));
            return;
        }
        if (m_store->connectionReferencedByOtherSolutions(removing)) {
            QMessageBox::information(
                this, QStringLiteral("提示"),
                QStringLiteral("该连线还被其他解决方案引用，请先切换到对应方案处理。"));
            return;
        }
        if (!refs.isEmpty()) {
            for (Step &s : m_store->solution().steps)
                if (s.kind == StepKind::SwapSeats && s.connectionId == removing)
                    s.connectionId = fallbackId;
            m_store->commitSolution();
        }
        m_store->removeConnection(removing, &error);
    }
    else if (!step && m_layoutList->currentRow() >= 0)
        m_store->removeClassroomLayout(
            m_layoutList->currentItem()->data(Qt::UserRole).toString(), &error);
    else if (!step && m_fullLayoutList->currentRow() >= 0) {
        const QString id = m_fullLayoutList->currentItem()->data(Qt::UserRole).toString();
        const QString name = fullLayoutName(id);
        const QStringList refs = m_store->fullLayoutReferences(id);
        if (!refs.isEmpty()) {
            QMessageBox::information(
                this, QStringLiteral("无法删除"),
                QStringLiteral("完整布局「%1」被以下位置引用：\n· %2")
                    .arg(name, refs.join(QStringLiteral("\n· "))));
            return;
        }
        if (QMessageBox::question(
                this, QStringLiteral("删除完整布局"),
                QStringLiteral("确定删除完整布局「%1」吗？").arg(name),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        m_store->removeFullLayout(id, &error);
    } else if (!step && m_connectionList->currentRow() >= 0) {
        const QString id = m_connectionList->currentItem()->data(Qt::UserRole).toString();
        QString name = id;
        for (const ConnectionRecord &c : m_store->connections())
            if (c.id == id) {
                name = c.name;
                break;
            }
        const QStringList refs = m_store->connectionReferences(id);
        if (!refs.isEmpty()) {
            QMessageBox::information(
                this, QStringLiteral("无法删除"),
                QStringLiteral("连线「%1」被以下位置引用：\n· %2")
                    .arg(name, refs.join(QStringLiteral("\n· "))));
            return;
        }
        if (QMessageBox::question(
                this, QStringLiteral("删除连线"),
                QStringLiteral("确定删除连线「%1」吗？").arg(name),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        m_store->removeConnection(id, &error);
    }
    if (!error.isEmpty())
        QMessageBox::information(this, QStringLiteral("提示"), error);
    refresh();
    emit recordsChanged();
}
