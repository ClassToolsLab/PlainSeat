/**
 * @file mainpage.cpp
 * @brief 主界面展示实现。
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
#include "mainpage.h"

#include "plainseatstore.h"
#include "seatcanvas.h"

#include <QColor>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

MainPage::MainPage(PlainSeatStore *store, QWidget *parent)
    : QWidget(parent), m_store(store) {
    buildUi();
    connect(m_store, &PlainSeatStore::dataChanged, this, [this]() {
        updateToolbar();
        refreshWeekList();
        refreshLayoutCombo();
    });
    connect(m_store, &PlainSeatStore::solutionChanged, this,
            &MainPage::refreshWeekList);
    connect(m_store, &PlainSeatStore::assignmentChanged, this, &MainPage::refreshCanvas);
    connect(m_store, &PlainSeatStore::layoutChanged, this, [this]() {
        refreshLayoutCombo();
        refreshCanvas();
    });
    connect(m_store, &PlainSeatStore::runtimeChanged, this, [this]() {
        updateToolbar();
        refreshWeekList();
        refreshLayoutCombo();
        refreshCanvas();
    });
    updateToolbar();
    refreshWeekList();
    refreshLayoutCombo();
    refreshCanvas();
}

void MainPage::buildUi() {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *toolbar = new QWidget(this);
    auto *toolbarLayout = new QHBoxLayout(toolbar);
    toolbarLayout->setContentsMargins(8, 6, 8, 6);
    m_prevBtn = new QPushButton(QStringLiteral("上一周"), toolbar);
    m_nextBtn = new QPushButton(QStringLiteral("下一周"), toolbar);
    m_resetBtn = new QPushButton(QStringLiteral("重置"), toolbar);
    m_weekLabel = new QLabel(toolbar);
    m_tempLabel = new QLabel(toolbar);
    m_tempLabel->setStyleSheet(QStringLiteral("color:#B45309; font-weight:bold;"));
    m_tempLabel->setVisible(false);
    m_status = new QLabel(toolbar);
    m_status->setStyleSheet(QStringLiteral("color:#6B7280;"));
    auto *hint = new QLabel(
        QStringLiteral("执行顺序、布局与换座连线请在左侧「换座方案」中编辑"), toolbar);
    hint->setStyleSheet(QStringLiteral("color:#6B7280;"));

    toolbarLayout->addWidget(m_prevBtn);
    toolbarLayout->addWidget(m_nextBtn);
    toolbarLayout->addWidget(m_resetBtn);
    toolbarLayout->addWidget(m_weekLabel);
    toolbarLayout->addWidget(m_tempLabel);
    toolbarLayout->addSpacing(8);
    toolbarLayout->addWidget(new QLabel(QStringLiteral("布局"), toolbar));
    m_layoutCombo = new QComboBox(toolbar);
    toolbarLayout->addWidget(m_layoutCombo);
    toolbarLayout->addSpacing(12);
    toolbarLayout->addWidget(hint);
    toolbarLayout->addStretch(1);
    toolbarLayout->addWidget(m_status);
    root->addWidget(toolbar);

    auto *body = new QWidget(this);
    auto *bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    m_canvas = new SeatCanvas(m_store, body);
    m_canvas->setMode(SeatCanvas::SeatView);
    bodyLayout->addWidget(m_canvas, 1);

    bodyLayout->addWidget(buildWeekPanel(body));
    root->addWidget(body, 1);

    connect(m_prevBtn, &QPushButton::clicked, this, &MainPage::onPrevWeek);
    connect(m_nextBtn, &QPushButton::clicked, this, &MainPage::onNextWeek);
    connect(m_resetBtn, &QPushButton::clicked, this, &MainPage::onReset);
    connect(m_layoutCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { onLayoutChanged(); });

    // 主界面拖动不再直接改运行态，而是生成/更新该周的临时层。
    connect(m_canvas, &SeatCanvas::groupSwapRequested, this,
            [this](int from, int to) {
                int week = m_store->currentWeek();
                if (week < 0)
                    week = 0;
                if (m_store->temporaryStepIndex(week) >= 0) {
                    const auto answer = QMessageBox::question(
                        this, QStringLiteral("临时层"),
                        QStringLiteral("该周已有临时层，是否覆盖？"),
                        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
                    if (answer != QMessageBox::Yes) {
                        refreshCanvas();
                        return;
                    }
                }
                QString error;
                const QString fullId = m_store->ensureTemporaryForDrag(week, &error);
                if (fullId.isEmpty()) {
                    showError(error);
                    return;
                }
                m_store->swapGroupSlotsInFullLayout(fullId, from, to);
                m_store->moveTemporaryStepToWeekEnd(week);
                refreshCanvas();
            });
    connect(m_canvas, &SeatCanvas::memberDropRequested, this,
            [this](const QString &personId, int fromSlot, int fromDesk, int toSlot,
                   int toDesk) {
                int week = m_store->currentWeek();
                if (week < 0)
                    week = 0;
                if (m_store->temporaryStepIndex(week) >= 0) {
                    const auto answer = QMessageBox::question(
                        this, QStringLiteral("临时层"),
                        QStringLiteral("该周已有临时层，是否覆盖？"),
                        QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
                    if (answer != QMessageBox::Yes) {
                        refreshCanvas();
                        return;
                    }
                }
                QString error;
                const QString fullId = m_store->ensureTemporaryForDrag(week, &error);
                if (fullId.isEmpty()) {
                    showError(error);
                    return;
                }
                m_store->movePersonInFullLayout(fullId, personId, fromSlot, fromDesk,
                                                toSlot, toDesk);
                m_store->moveTemporaryStepToWeekEnd(week);
                refreshCanvas();
            });
}

QWidget *MainPage::buildWeekPanel(QWidget *parent) {
    auto *panel = new QWidget(parent);
    panel->setMaximumWidth(240);
    auto *v = new QVBoxLayout(panel);
    v->setContentsMargins(8, 8, 8, 8);
    v->setSpacing(6);

    auto *title = new QLabel(QStringLiteral("周次（预览）"), panel);
    QFont titleFont = title->font();
    titleFont.setBold(true);
    title->setFont(titleFont);
    v->addWidget(title);

    m_weekList = new QListWidget(panel);
    // 只用于预览与选择，不允许拖动排序或编辑。
    m_weekList->setDragDropMode(QAbstractItemView::NoDragDrop);
    m_weekList->setDragEnabled(false);
    m_weekList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_weekList->setSelectionMode(QAbstractItemView::SingleSelection);
    v->addWidget(m_weekList, 1);

    m_switchBtn = new QPushButton(QStringLiteral("切换到此周"), panel);
    m_switchBtn->setEnabled(false);
    v->addWidget(m_switchBtn);

    auto *hint = new QLabel(
        QStringLiteral("点击某一周仅预览（只读）；点「切换到此周」才会真正执行到该周。"),
        panel);
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color:#6B7280;"));
    v->addWidget(hint);

    connect(m_weekList, &QListWidget::currentRowChanged, this,
            [this](int) { onWeekSelected(); });
    connect(m_switchBtn, &QPushButton::clicked, this, &MainPage::onSwitchToWeek);
    return panel;
}

void MainPage::refreshLayoutCombo() {
    if (!m_layoutCombo || m_layoutLoading)
        return;
    m_layoutLoading = true;
    {
        const QSignalBlocker blocker(m_layoutCombo);
        m_layoutCombo->clear();
        for (const plainseat::ClassroomLayout &l : m_store->classroomLayouts())
            m_layoutCombo->addItem(l.name, l.id);
        const int index = m_layoutCombo->findData(m_store->activeClassroomLayoutId());
        if (index >= 0)
            m_layoutCombo->setCurrentIndex(index);
    }
    m_layoutLoading = false;
}

void MainPage::onLayoutChanged() {
    if (m_layoutLoading)
        return;
    const QString id = m_layoutCombo->currentData().toString();
    if (id.isEmpty())
        return;
    int week = m_store->currentWeek();
    if (week < 0)
        week = 0;
    QString error;
    if (!m_store->applyLayoutToTemporaryLayer(id, week, &error)) {
        showError(error);
        refreshLayoutCombo();
        return;
    }
    refreshWeekList();
    refreshCanvas();
    m_status->setText(
        QStringLiteral("已切换布局（记录到第 %1 周临时层）").arg(week + 1));
}

void MainPage::refreshWeekList() {
    if (!m_weekList || m_loading)
        return;
    m_loading = true;
    const QList<plainseat::WeekBlock> blocks = m_store->weekBlocks();
    if (m_previewWeek >= blocks.size())
        m_previewWeek = -1;
    const int current = m_store->currentWeek();

    const QSignalBlocker blocker(m_weekList);
    m_weekList->clear();

    auto *liveItem = new QListWidgetItem(QStringLiteral("当前（实时）"), m_weekList);
    liveItem->setData(Qt::UserRole, -1);
    const QHash<int, PlainSeatProblem> problems = m_store->weekProblems();
    for (int i = 0; i < blocks.size(); ++i) {
        QString label = QStringLiteral("第 %1 周").arg(i + 1);
        if (i == current)
            label += QStringLiteral("（当前）");
        const PlainSeatProblem problem = problems.value(i);
        if (!problem.reason.isEmpty())
            label += QStringLiteral("（不可用）");
        auto *item = new QListWidgetItem(label, m_weekList);
        item->setData(Qt::UserRole, i);
        if (!problem.reason.isEmpty()) {
            item->setForeground(QColor(0xD9, 0x53, 0x4F));
            item->setToolTip(problem.reason);
        }
    }

    int row = 0;  // 默认「当前（实时）」
    for (int i = 0; i < m_weekList->count(); ++i) {
        if (m_weekList->item(i)->data(Qt::UserRole).toInt() == m_previewWeek) {
            row = i;
            break;
        }
    }
    m_weekList->setCurrentRow(row);

    m_switchBtn->setEnabled(m_previewWeek >= 0 && m_previewWeek != current);
    m_switchBtn->setText(m_previewWeek >= 0
                             ? QStringLiteral("切换到第 %1 周").arg(m_previewWeek + 1)
                             : QStringLiteral("切换到此周"));
    m_loading = false;
}

void MainPage::onWeekSelected() {
    if (m_loading || !m_weekList)
        return;
    QListWidgetItem *item = m_weekList->currentItem();
    m_previewWeek = item ? item->data(Qt::UserRole).toInt() : -1;
    m_switchBtn->setEnabled(m_previewWeek >= 0 &&
                            m_previewWeek != m_store->currentWeek());
    if (m_previewWeek >= 0)
        m_switchBtn->setText(QStringLiteral("切换到第 %1 周").arg(m_previewWeek + 1));
    else
        m_switchBtn->setText(QStringLiteral("切换到此周"));
    refreshCanvas();
    if (m_previewWeek >= 0) {
        const QString problem = m_store->weekProblems().value(m_previewWeek).reason;
        if (!problem.isEmpty())
            m_status->setText(QStringLiteral("第 %1 周不可用：%2")
                                  .arg(m_previewWeek + 1)
                                  .arg(problem));
    }
}

void MainPage::onSwitchToWeek() {
    if (m_previewWeek < 0)
        return;
    const QString problem = m_store->weekProblems().value(m_previewWeek).reason;
    if (!problem.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("该周不可用"),
                             QStringLiteral("第 %1 周不可用：%2")
                                 .arg(m_previewWeek + 1)
                                 .arg(problem));
        m_status->setText(QStringLiteral("第 %1 周不可用：%2")
                              .arg(m_previewWeek + 1)
                              .arg(problem));
        return;
    }
    QString error;
    if (!m_store->goToWeek(m_previewWeek, &error)) {
        showError(error);
        return;
    }
    m_previewWeek = m_store->currentWeek();
    updateToolbar();
    refreshWeekList();
    refreshCanvas();
    m_status->setText(QStringLiteral("已切换到第 %1 周").arg(m_previewWeek + 1));
}

void MainPage::refreshCanvas() {
    if (m_previewWeek >= 0) {
        const QList<plainseat::WeekBlock> blocks = m_store->weekBlocks();
        if (m_previewWeek < blocks.size()) {
            // 周预览只读，不允许直接拖动。
            const plainseat::StepPreview preview =
                m_store->previewAtStep(blocks.at(m_previewWeek).endStep);
            m_canvas->setMode(SeatCanvas::SeatView);
            m_canvas->setClassroomLayoutId(preview.layoutId);
            m_canvas->setPreview(preview.layoutId, preview.assignment, preview.seats);
            m_canvas->setPreviewEditable(false);
            m_canvas->reload();
            m_status->setText(
                QStringLiteral("预览第 %1 周（只读），点「切换到此周」才会生效。")
                    .arg(m_previewWeek + 1));
            return;
        }
    }
    m_canvas->setMode(SeatCanvas::SeatView);
    m_canvas->clearPreview();
    m_canvas->setClassroomLayoutId(m_store->activeClassroomLayoutId());
    m_canvas->setPreviewEditable(false);
    m_canvas->reload();
}

void MainPage::updateToolbar() {
    const int week = m_store->currentWeek();
    m_weekLabel->setText(week < 0 ? QStringLiteral("尚未开始")
                                  : QStringLiteral("当前第 %1 周").arg(week + 1));
    if (m_tempLabel) {
        const bool hasTemp = week >= 0 && m_store->temporaryStepIndex(week) >= 0;
        m_tempLabel->setText(hasTemp ? QStringLiteral("已启用临时层") : QString());
        m_tempLabel->setVisible(hasTemp);
    }
    m_prevBtn->setEnabled(week >= 0);
}

void MainPage::onNextWeek() {
    QString error;
    if (!m_store->executeNextWeek(&error)) {
        showError(error);
        return;
    }
    m_previewWeek = -1;
    m_status->setText(QStringLiteral("已执行下一周"));
    updateToolbar();
    refreshWeekList();
    refreshCanvas();
}

void MainPage::onPrevWeek() {
    QString error;
    if (!m_store->executePrevWeek(&error)) {
        showError(error);
        return;
    }
    m_previewWeek = -1;
    m_status->clear();
    updateToolbar();
    refreshWeekList();
    refreshCanvas();
}

void MainPage::onReset() {
    m_store->resetRuntime();
    m_previewWeek = -1;
    m_status->clear();
    updateToolbar();
    refreshWeekList();
    refreshCanvas();
}

void MainPage::showError(const QString &message) {
    m_status->setText(message);
    QMessageBox::information(this, QStringLiteral("提示"), message);
}
