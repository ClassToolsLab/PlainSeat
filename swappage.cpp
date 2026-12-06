/**
 * @file swappage.cpp
 * @brief 换座页实现。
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
#include "swappage.h"

#include "plainseatstore.h"
#include "seatcanvas.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QGridLayout>
#include <QTabWidget>
#include <QVBoxLayout>

using namespace plainseat;

namespace {
/// 换座方法标题：当前布局 → 下一布局。
QString methodTitle(const PlainSeatStore *store, const SwapMethod &m) {
    const ClassroomLayout *a = findClassroomLayout(store->classroomLayouts(), m.fromLayoutId);
    const ClassroomLayout *b = findClassroomLayout(store->classroomLayouts(), m.toLayoutId);
    return QStringLiteral("%1 → %2").arg(a ? a->name : QStringLiteral("?"),
                                         b ? b->name : QStringLiteral("?"));
}

} // namespace

SwapPage::SwapPage(PlainSeatStore *store, QWidget *parent)
    : QWidget(parent), m_store(store) {
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    // 左：画布。
    auto *left = new QVBoxLayout();
    auto *topRow = new QHBoxLayout();
    topRow->addWidget(new QLabel(QStringLiteral("教室布局"), this));
    m_classroomCombo = new QComboBox(this);
    m_classroomCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_classroomCombo->setMinimumContentsLength(4);
    topRow->addWidget(m_classroomCombo, 1);
    topRow->addSpacing(12);
    topRow->addWidget(new QLabel(QStringLiteral("换座方案"), this));
    m_planCombo = new QComboBox(this);
    m_planCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_planCombo->setMinimumContentsLength(4);
    topRow->addWidget(m_planCombo, 1);
    auto *newPlanBtn = new QPushButton(QStringLiteral("新建方案"), this);
    auto *delPlanBtn = new QPushButton(QStringLiteral("删除方案"), this);
    topRow->addWidget(newPlanBtn);
    topRow->addWidget(delPlanBtn);
    left->addLayout(topRow);

    // 方案重命名：名字会同步显示在主界面与各选择框。
    auto *nameRow = new QHBoxLayout();
    nameRow->addWidget(new QLabel(QStringLiteral("方案名"), this));
    m_planNameEdit = new QLineEdit(this);
    m_planNameEdit->setPlaceholderText(QStringLiteral("给换座方案起个名字"));
    nameRow->addWidget(m_planNameEdit, 1);
    auto *renamePlanBtn = new QPushButton(QStringLiteral("应用名"), this);
    nameRow->addWidget(renamePlanBtn);
    left->addLayout(nameRow);

    m_canvas = new SeatCanvas(m_store, this);
    left->addWidget(m_canvas, 1);

    root->addLayout(left, 2);

    // 右：用标签页分区，避免所有内容挤在一列里难以阅读和点击。
    auto *right = new QVBoxLayout();
    auto *tabs = new QTabWidget(this);
    tabs->setMinimumWidth(340);

    // ---- 标签一：方法与连线 ----
    auto *methPage = new QWidget(this);
    auto *methLay = new QVBoxLayout(methPage);
    methLay->setContentsMargins(8, 8, 8, 8);

    auto *methBox = new QGroupBox(QStringLiteral("方法链"), methPage);
    methBox->setMinimumHeight(320);
    auto *methBoxLay = new QVBoxLayout(methBox);
    m_methodList = new QListWidget(methBox);
    m_methodList->setMinimumHeight(200);
    m_methodList->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    methBoxLay->addWidget(m_methodList, 1);

    auto *formLay = new QGridLayout();
    formLay->addWidget(new QLabel(QStringLiteral("当前布局"), methBox), 0, 0);
    m_fromCombo = new QComboBox(methBox);
    m_fromCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_fromCombo->setMinimumContentsLength(4);
    formLay->addWidget(m_fromCombo, 0, 1);
    formLay->addWidget(new QLabel(QStringLiteral("下一个布局"), methBox), 1, 0);
    m_toCombo = new QComboBox(methBox);
    m_toCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_toCombo->setMinimumContentsLength(4);
    formLay->addWidget(m_toCombo, 1, 1);
    formLay->setColumnStretch(1, 1);
    methBoxLay->addLayout(formLay);

    auto *fromHint = new QLabel(QStringLiteral("（只有第一个方法可改「当前布局」）"), methBox);
    fromHint->setStyleSheet(QStringLiteral("color:#8A94A3;"));
    methBoxLay->addWidget(fromHint);

    // 「自动接回起点」为可选项：关闭后只用手动方法循环推进，直到所有人回到原点。
    m_autoCloseCheck = new QCheckBox(QStringLiteral("自动生成末位「接回起点」"), methBox);
    m_autoCloseCheck->setToolTip(
        QStringLiteral("按第 1 个方法的位移生成末位方法；关闭后只按手动方法循环推进。"));
    methBoxLay->addWidget(m_autoCloseCheck);

    auto *methOps1 = new QHBoxLayout();
    auto *addMethodBtn = new QPushButton(QStringLiteral("添加方法"), methBox);
    auto *delMethodBtn = new QPushButton(QStringLiteral("删除所选"), methBox);
    methOps1->addWidget(addMethodBtn);
    methOps1->addWidget(delMethodBtn);

    auto *methOps2 = new QHBoxLayout();
    auto *clearBtn = new QPushButton(QStringLiteral("清空连线"), methBox);
    auto *autoBtn = new QPushButton(QStringLiteral("自动补全"), methBox);
    methOps2->addWidget(clearBtn);
    methOps2->addWidget(autoBtn);

    m_previewBtn = new QPushButton(QStringLiteral("退出编辑，只看座位"), methBox);
    m_previewBtn->setCheckable(true);

    methBoxLay->addLayout(methOps1);
    methBoxLay->addLayout(methOps2);
    methBoxLay->addWidget(m_previewBtn);
    methLay->addWidget(methBox, 3);

    auto *methTip = new QLabel(
        QStringLiteral("在左侧画布上：从蓝点拖到橙点连线，右键删线；单击蓝点可追踪其去向。"),
        methPage);
    methTip->setWordWrap(true);
    methTip->setStyleSheet(QStringLiteral("color:#6B7280;"));
    methLay->addWidget(methTip);
    tabs->addTab(methPage, QStringLiteral("方法与连线"));

    // ---- 标签二：位点追踪 ----
    auto *tracePage = new QWidget(this);
    auto *traceLay = new QVBoxLayout(tracePage);
    traceLay->setContentsMargins(8, 8, 8, 8);
    m_traceLabel = new QLabel(tracePage);
    m_traceLabel->setWordWrap(true);
    m_traceLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_traceLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    traceLay->addWidget(m_traceLabel, 1);
    auto *clearTraceBtn = new QPushButton(QStringLiteral("清除追踪"), tracePage);
    traceLay->addWidget(clearTraceBtn, 0, Qt::AlignLeft);
    tabs->addTab(tracePage, QStringLiteral("位点追踪"));

    // ---- 标签三：当前排布（独立于方法链，拖动小组交换位置）----
    auto *seatPage = new QWidget(this);
    auto *seatLay = new QVBoxLayout(seatPage);
    seatLay->setContentsMargins(8, 8, 8, 8);
    m_seatPreview = new SeatCanvas(m_store, seatPage);
    m_seatPreview->setMode(SeatCanvas::SeatView);
    m_seatPreview->setMinimumSize(220, 220);
    seatLay->addWidget(m_seatPreview, 1);
    auto *createCombBtn = new QPushButton(QStringLiteral("由当前换座法生成组合法"), seatPage);
    seatLay->addWidget(createCombBtn);
    auto *seatHint = new QLabel(QStringLiteral("拖动一个小组到另一个位置，即可交换两者。"), seatPage);
    seatHint->setStyleSheet(QStringLiteral("color:#6B7280;"));
    seatLay->addWidget(seatHint);
    tabs->addTab(seatPage, QStringLiteral("当前排布"));

    right->addWidget(tabs, 1);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setStyleSheet(QStringLiteral("padding:8px;border:1px solid palette(mid);"
                                                "border-radius:6px;background:palette(base);"));
    right->addWidget(m_statusLabel);

    auto *ops = new QHBoxLayout();
    auto *validateBtn = new QPushButton(QStringLiteral("校验"), this);
    auto *prevBtn = new QPushButton(QStringLiteral("应用上一步"), this);
    prevBtn->setToolTip(QStringLiteral("回到上一周的排布（倒回一周，不会再次执行方法）"));
    auto *applyBtn = new QPushButton(QStringLiteral("应用下一步"), this);
    auto *resetBtn = new QPushButton(QStringLiteral("重置当前排布"), this);
    auto *saveBtn = new QPushButton(QStringLiteral("保存"), this);
    ops->addWidget(validateBtn);
    ops->addWidget(prevBtn);
    ops->addWidget(applyBtn);
    ops->addWidget(resetBtn);
    ops->addWidget(saveBtn);
    right->addLayout(ops);
    right->addStretch();
    root->addLayout(right, 1);

    connect(m_classroomCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_loading || index < 0)
            return;
        m_store->setActiveClassroomLayoutId(m_classroomCombo->itemData(index).toString());
    });
    connect(m_planCombo, &QComboBox::currentIndexChanged, this, &SwapPage::onPlanSelected);
    connect(renamePlanBtn, &QPushButton::clicked, this, &SwapPage::onRenamePlan);
    connect(m_planNameEdit, &QLineEdit::returnPressed, this, &SwapPage::onRenamePlan);
    connect(m_methodList, &QListWidget::currentRowChanged, this, &SwapPage::onMethodSelected);
    connect(newPlanBtn, &QPushButton::clicked, this, &SwapPage::onAddPlan);
    connect(delPlanBtn, &QPushButton::clicked, this, &SwapPage::onRemovePlan);
    connect(addMethodBtn, &QPushButton::clicked, this, &SwapPage::onAddMethod);
    connect(delMethodBtn, &QPushButton::clicked, this, &SwapPage::onDeleteMethod);
    connect(autoBtn, &QPushButton::clicked, this, &SwapPage::onAutoComplete);
    connect(clearBtn, &QPushButton::clicked, this, &SwapPage::onClearMethod);
    connect(m_autoCloseCheck, &QCheckBox::toggled, this, &SwapPage::onAutoCloseToggled);
    connect(m_fromCombo, &QComboBox::currentIndexChanged, this, &SwapPage::onFromLayoutChanged);
    connect(m_toCombo, &QComboBox::currentIndexChanged, this, &SwapPage::onToLayoutChanged);
    connect(m_previewBtn, &QPushButton::toggled, this, [this](bool on) {
        m_showSeats = on;
        syncCanvas();
    });
    connect(clearTraceBtn, &QPushButton::clicked, this, &SwapPage::onClearTrace);
    connect(m_canvas, &SeatCanvas::planEdited, this, &SwapPage::onPlanEdited);
    connect(m_canvas, &SeatCanvas::nodeMarked, this, &SwapPage::onNodeMarked);
    connect(m_seatPreview, &SeatCanvas::groupSwapRequested, this, &SwapPage::onSeatGroupSwap);
    connect(createCombBtn, &QPushButton::clicked, this, &SwapPage::onCreateCombination);
    connect(m_store, &PlainSeatStore::dataChanged, this, &SwapPage::refresh);
    connect(m_store, &PlainSeatStore::assignmentChanged, this, [this]() {
        m_canvas->setClassroomLayoutId(m_store->activeClassroomLayoutId());
        m_canvas->reload();
        m_seatPreview->setClassroomLayoutId(m_store->activeClassroomLayoutId());
        m_seatPreview->reload();
        updateStatus();
    });
    // 布局几何变化：只重绘画布，不重建方案/方法列表，避免打断当前编辑。
    connect(m_store, &PlainSeatStore::layoutChanged, this, [this]() {
        m_canvas->setClassroomLayoutId(m_store->activeClassroomLayoutId());
        m_canvas->reload();
        m_seatPreview->setClassroomLayoutId(m_store->activeClassroomLayoutId());
        m_seatPreview->reload();
        updateStatus();
    });
    connect(validateBtn, &QPushButton::clicked, this, &SwapPage::onValidate);
    connect(prevBtn, &QPushButton::clicked, this, &SwapPage::onApplyPrev);
    connect(applyBtn, &QPushButton::clicked, this, &SwapPage::onApply);
    connect(resetBtn, &QPushButton::clicked, this, &SwapPage::onReset);
    connect(saveBtn, &QPushButton::clicked, this, [this]() { m_store->save(); });

    refresh();
}

void SwapPage::refresh() {
    if (m_loading)
        return;
    m_loading = true;

    const QString activeCl = m_store->activeClassroomLayoutId();
    m_classroomCombo->clear();
    for (const ClassroomLayout &c : m_store->classroomLayouts())
        m_classroomCombo->addItem(c.name, c.id);
    const int ci = m_classroomCombo->findData(activeCl);
    m_classroomCombo->setCurrentIndex(ci >= 0 ? ci : 0);

    m_planCombo->clear();
    for (const SwapPlan &p : m_store->swapPlans())
        if (p.kind == PlanKind::Method)
            m_planCombo->addItem(p.name, p.id);

    // 本页只维护自己的选择，不回写全局活动方案：否则主界面选中的组合法
    // 会被这里刷新成第一个换座法，导致跨页面「当前方案」错位。
    if (m_planId.isEmpty()) {
        const QString active = m_store->activeSwapPlanId();
        if (const SwapPlan *ap = m_store->swapPlan(active);
            ap && ap->kind == PlanKind::Method)
            m_planId = active;
    }
    int pi = m_planCombo->findData(m_planId);
    if (pi < 0 && m_planCombo->count() > 0) {
        pi = 0;
        m_planId = m_planCombo->itemData(0).toString();
    } else if (pi < 0) {
        m_planId.clear();
    }
    m_planCombo->setCurrentIndex(pi);

    const SwapPlan *plan = m_store->swapPlan(m_planId);
    if (!plan || plan->kind != PlanKind::Method) {
        m_showSeats = false;
        m_traceLayoutId.clear();
        m_traceIndex = -1;
        m_traceMethod = -1;
    }

    m_loading = false;
    if (m_planNameEdit)
        m_planNameEdit->setText(plan ? plan->name : QString());
    rebuildMethodList();
    syncCanvas();
    rebuildTrace();
    updateStatus();
}

void SwapPage::syncCanvas() {
    const SwapPlan *plan = m_store->swapPlan(currentPlanId());
    const bool method = plan && plan->kind == PlanKind::Method;
    const bool edit = method && !m_showSeats; // 取消勾选「展示座位」即回到编辑模式
    m_canvas->setMode(edit ? SeatCanvas::MethodEdit : SeatCanvas::SeatView);
    m_canvas->setClassroomLayoutId(m_store->activeClassroomLayoutId());
    m_canvas->setSwapPlanId(edit ? plan->id : QString());
    if (edit) {
        int row = m_methodList->currentRow();
        if (row < 0 || row >= plan->methods.size())
            row = plan->methods.isEmpty() ? -1 : 0;
        m_canvas->setMethodIndex(row);
    }
    if (m_previewBtn) {
        QSignalBlocker blocker(m_previewBtn);
        m_previewBtn->setChecked(m_showSeats);
    }
    if (m_seatPreview) {
        m_seatPreview->setClassroomLayoutId(m_store->activeClassroomLayoutId());
        m_seatPreview->reload();
    }
    m_canvas->reload();
}

void SwapPage::onPlanSelected(int index) {
    if (m_loading || index < 0)
        return;
    m_showSeats = false; // 切换方案时回到编辑模式
    m_traceLayoutId.clear();
    m_traceIndex = -1;
    m_traceMethod = -1;
    m_planId = m_planCombo->itemData(index).toString();
    // 选择方案只影响本页，不回写全局活动方案。
    refresh();
}

void SwapPage::onRenamePlan() {
    SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p || !m_planNameEdit)
        return;
    const QString name = m_planNameEdit->text().trimmed();
    if (name.isEmpty() || name == p->name)
        return;
    p->name = name;
    m_store->persistAndNotify();
}

void SwapPage::onAddPlan() {
    SwapPlan p;
    p.id = PlainSeatStore::newId(QStringLiteral("sp"));
    p.kind = PlanKind::Method;
    p.name = QStringLiteral("换座法%1").arg(m_store->swapPlans().size() + 1);
    m_store->swapPlans().append(p);
    m_planId = p.id;
    m_store->persistAndNotify();
}

void SwapPage::onRemovePlan() {
    const QString id = currentPlanId();
    if (id.isEmpty())
        return;
    if (QMessageBox::question(this, QStringLiteral("确认"),
                              QStringLiteral("删除当前换座方案？")) != QMessageBox::Yes)
        return;
    for (int i = 0; i < m_store->swapPlans().size(); ++i) {
        if (m_store->swapPlans().at(i).id == id) {
            m_store->swapPlans().removeAt(i);
            break;
        }
    }
    m_planId.clear();
    m_store->persistAndNotify();
}

void SwapPage::onPlanEdited() {
    // 画布改动了某条手动方法的连线 → 重算「自动接回起点」的连线。
    SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (p && p->kind == PlanKind::Method)
        refreshMethodChain(p->methods, m_store->classroomLayouts(), p->autoClose);
    m_store->save();
    m_store->notifyChanged();
    rebuildMethodList();
    rebuildTrace();
    updateStatus();
}

void SwapPage::onNodeMarked(int index) {
    SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p || p->kind != PlanKind::Method)
        return;
    const int cur = m_methodList ? m_methodList->currentRow() : -1;
    if (cur < 0 || cur >= p->methods.size())
        return;
    const QString layoutId = p->methods.at(cur).fromLayoutId;
    // 再次点击同一位点 = 取消标记。
    if (index < 0 || (m_traceLayoutId == layoutId && m_traceIndex == index)) {
        m_traceLayoutId.clear();
        m_traceIndex = -1;
        m_traceMethod = -1;
    } else {
        m_traceLayoutId = layoutId;
        m_traceIndex = index;
        m_traceMethod = cur;
    }
    rebuildTrace();
}

void SwapPage::onClearTrace() {
    m_traceLayoutId.clear();
    m_traceIndex = -1;
    m_traceMethod = -1;
    rebuildTrace();
}

void SwapPage::onCreateCombination() {
    SwapPlan *src = m_store->swapPlan(currentPlanId());
    if (!src || src->kind != PlanKind::Method) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先在「换座法」中选一个方案。"));
        return;
    }
    const QList<PlanOption> options = m_store->planOptions(*src);
    if (options.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("无法生成"),
                                 QStringLiteral("当前换座法还枚举不出循环，请先补全各方法。"));
        return;
    }

    SwapPlan comb;
    comb.id = PlainSeatStore::newId(QStringLiteral("sp"));
    comb.kind = PlanKind::Combination;
    comb.name = QStringLiteral("组合法%1（由 %2 生成）")
                    .arg(m_store->swapPlans().size() + 1)
                    .arg(src->name);
    for (const PlanOption &o : options) {
        Arrangement a;
        a.layoutId = o.layoutId;
        a.assignment = o.assignment;
        a.seats = o.seats;
        comb.arrangements.append(a);
    }
    m_store->swapPlans().append(comb);
    m_store->persistAndNotify(); // 主界面据此刷新方案列表
    QMessageBox::information(
        this, QStringLiteral("已生成组合法"),
        QStringLiteral("已按当前换座法的 %1 周排布生成组合法「%2」，可在主界面选择使用。")
            .arg(comb.arrangements.size())
            .arg(comb.name));
}

void SwapPage::onSeatGroupSwap(int fromSlot, int toSlot) {
    // 先记下改动前对应的是第几周，改动后再反推回第 0 周。
    SwapPlan *p = m_store->swapPlan(currentPlanId());
    int weekIndex = -1;
    if (p && p->kind == PlanKind::Method) {
        const QList<PlanOption> options = m_store->planOptions(*p);
        const QString layoutId = m_store->activeClassroomLayoutId();
        const QHash<QString, QString> assign = m_store->assignment();
        for (int i = 0; i < options.size(); ++i) {
            if (options.at(i).layoutId == layoutId && options.at(i).assignment == assign) {
                weekIndex = i;
                break;
            }
        }
    }

    if (!m_store->swapGroupSlots(fromSlot, toSlot))
        return;
    if (p && p->kind == PlanKind::Method && weekIndex >= 0)
        m_store->updatePlanBaseFromCurrent(*p, weekIndex);
    m_seatPreview->reload();
    m_canvas->reload();
    updateStatus();
}

void SwapPage::onAddMethod() {
    SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p || p->kind != PlanKind::Method)
        return;
    SwapMethod m;
    // 优先插在「当前所选手动方法」之后；否则插到「自动接回起点」之前。
    int insertAt = p->methods.size();
    const int sel = m_methodList ? m_methodList->currentRow() : -1;
    if (sel >= 0 && sel < p->methods.size() && !p->methods.at(sel).autoClosing) {
        insertAt = sel + 1;
    } else {
        for (int i = 0; i < p->methods.size(); ++i)
            if (p->methods.at(i).autoClosing) {
                insertAt = i;
                break;
            }
    }
    if (insertAt > 0) {
        // 接在上一方法之后；默认「下一个布局」与上一方法相同，待用户修改。
        m.fromLayoutId = p->methods.at(insertAt - 1).toLayoutId;
        m.toLayoutId = m.fromLayoutId;
    } else {
        // 第一个方法：以当前教室布局为起点（随后可在右侧改「当前布局」）。
        const ClassroomLayout *cl = m_store->activeClassroomLayout();
        m.fromLayoutId = cl ? cl->id : QString();
        m.toLayoutId = m.fromLayoutId;
    }
    p->methods.insert(insertAt, m);
    refreshMethodChain(p->methods, m_store->classroomLayouts(), p->autoClose);
    m_store->save();
    m_store->notifyChanged();
    rebuildMethodList();
    m_methodList->setCurrentRow(insertAt);
    syncCanvas();
    rebuildTrace();
    updateStatus();
}

void SwapPage::onDeleteMethod() {
    SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p || p->kind != PlanKind::Method)
        return;
    const int row = m_methodList->currentRow();
    if (row < 0 || row >= p->methods.size())
        return;
    if (p->methods.at(row).autoClosing) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("「自动接回起点」的方法由系统生成，不能删除。"));
        return;
    }
    p->methods.removeAt(row);
    refreshMethodChain(p->methods, m_store->classroomLayouts(), p->autoClose);
    m_store->save();
    m_store->notifyChanged();
    rebuildMethodList();
    syncCanvas();
    rebuildTrace();
    updateStatus();
}

void SwapPage::onFromLayoutChanged(int index) {
    if (m_loading || index < 0)
        return;
    SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p || p->kind != PlanKind::Method || p->methods.isEmpty())
        return;
    // 只有第一个方法（循环起点）的「当前布局」可改。
    if (m_methodList->currentRow() != 0)
        return;
    p->methods[0].fromLayoutId = m_fromCombo->itemData(index).toString();
    refreshMethodChain(p->methods, m_store->classroomLayouts(), p->autoClose);
    m_store->save();
    m_store->notifyChanged();
    rebuildMethodList();
    syncCanvas();
    rebuildTrace();
    updateStatus();
}

void SwapPage::onToLayoutChanged(int index) {
    if (m_loading || index < 0)
        return;
    SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p || p->kind != PlanKind::Method)
        return;
    const int row = m_methodList->currentRow();
    if (row < 0 || row >= p->methods.size() || p->methods.at(row).autoClosing)
        return;
    p->methods[row].toLayoutId = m_toCombo->itemData(index).toString();
    refreshMethodChain(p->methods, m_store->classroomLayouts(), p->autoClose);
    m_store->save();
    m_store->notifyChanged();
    rebuildMethodList();
    syncCanvas();
    rebuildTrace();
    updateStatus();
}

void SwapPage::onMethodSelected(int row) {
    if (m_loading)
        return;
    m_canvas->setMethodIndex(row);
    m_canvas->reload();
    rebuildTrace();
    syncMethodCombos();
}

void SwapPage::onAutoComplete() {
    SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p || p->kind != PlanKind::Method)
        return;
    QString err;
    if (!completeMethodRing(*p, m_store->classroomLayouts(), &err)) {
        QMessageBox::information(this, QStringLiteral("无法补全"), err);
        return;
    }
    m_store->save();
    m_store->notifyChanged();
    rebuildMethodList();
    m_canvas->reload();
    rebuildTrace();
    updateStatus();
}

void SwapPage::onClearMethod() {
    SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p || p->kind != PlanKind::Method)
        return;
    const int row = m_methodList->currentRow();
    if (row < 0 || row >= p->methods.size())
        return;
    if (p->methods.at(row).autoClosing) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("「自动接回起点」的方法由系统生成，不能清空。"));
        return;
    }
    p->methods[row].edges.clear();
    // 手动方法被清空 → 合成位移不完整，「自动接回起点」的连线随之清空。
    refreshMethodChain(p->methods, m_store->classroomLayouts(), p->autoClose);
    m_store->save();
    m_store->notifyChanged();
    m_canvas->reload();
    rebuildMethodList();
    rebuildTrace();
    updateStatus();
}

void SwapPage::onAutoCloseToggled(bool on) {
    if (m_loading)
        return;
    SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p || p->kind != PlanKind::Method)
        return;
    p->autoClose = on;
    // 关闭时去掉末位「自动接回起点」的方法，只保留手动方法循环推进；
    // 打开时按第 1 个方法的位移重新生成该方法。
    refreshMethodChain(p->methods, m_store->classroomLayouts(), p->autoClose);
    // 方法链条目增减，原先记录的追踪起点可能失效，一并清除。
    m_traceLayoutId.clear();
    m_traceIndex = -1;
    m_traceMethod = -1;
    m_store->save();
    m_store->notifyChanged();
    rebuildMethodList();
    syncCanvas();
    rebuildTrace();
    updateStatus();
}

void SwapPage::onValidate() {
    updateStatus();
    const SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p) {
        QMessageBox::information(this, QStringLiteral("校验"),
                                 QStringLiteral("请先新建或选择一个换座方案。"));
        return;
    }
    const PlanCheck c = checkPlan(*p, m_store->classroomLayouts());
    QString msg;
    if (!c.ok)
        msg = QStringLiteral("校验未通过：\n") + c.errors.join(QLatin1Char('\n'));
    else
        msg = c.hint;
    QMessageBox::information(this, QStringLiteral("校验结果"), msg);
}

void SwapPage::onApply() {
    const SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先新建或选择一个换座方案。"));
        return;
    }
    const PlanCheck c = checkPlan(*p, m_store->classroomLayouts());
    if (!c.ok) {
        QMessageBox::warning(this, QStringLiteral("无法应用"),
                             QStringLiteral("方案校验未通过：\n") +
                                 c.errors.join(QLatin1Char('\n')));
        return;
    }
    m_store->applyNextStep(*p); // 发出 assignmentChanged → 画布刷新
}

void SwapPage::onApplyPrev() {
    const SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先新建或选择一个换座方案。"));
        return;
    }
    const PlanCheck c = checkPlan(*p, m_store->classroomLayouts());
    if (!c.ok) {
        QMessageBox::warning(this, QStringLiteral("无法应用"),
                             QStringLiteral("方案校验未通过：\n") +
                                 c.errors.join(QLatin1Char('\n')));
        return;
    }
    m_store->applyPrevStep(*p); // 倒回上一周；发出 assignmentChanged → 画布刷新
}

void SwapPage::onReset() {
    m_store->resetAssignmentAndNotify();
}

void SwapPage::rebuildMethodList() {
    const int prev = m_methodList->currentRow();
    m_methodList->clear();
    const SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p || p->kind != PlanKind::Method) {
        syncMethodCombos();
        return;
    }
    const int cur = m_store->planStep(p->id);
    for (int i = 0; i < p->methods.size(); ++i) {
        const SwapMethod &m = p->methods.at(i);
        const ClassroomLayout *b = findClassroomLayout(m_store->classroomLayouts(), m.toLayoutId);
        const int total = b ? b->positions.size() : 0;
        const QString mark = (i == cur) ? QStringLiteral(" ← 当前") : QString();
        const QString tag = m.autoClosing ? QStringLiteral(" · 自动") : QString();
        auto *item = new QListWidgetItem(
            QStringLiteral("%1. %2%3  %4/%5%6")
                .arg(i + 1)
                .arg(methodTitle(m_store, m))
                .arg(tag)
                .arg(m.edges.size())
                .arg(total)
                .arg(mark));
        item->setToolTip(QStringLiteral("%1（已连 %2/%3 个位点）")
                             .arg(methodTitle(m_store, m))
                             .arg(m.edges.size())
                             .arg(total));
        m_methodList->addItem(item);
    }
    if (prev >= 0 && prev < m_methodList->count())
        m_methodList->setCurrentRow(prev);
    else if (m_methodList->count())
        m_methodList->setCurrentRow(0);
    syncMethodCombos();
}

void SwapPage::syncMethodCombos() {
    if (!m_fromCombo || !m_toCombo)
        return;
    QSignalBlocker blockFrom(m_fromCombo);
    QSignalBlocker blockTo(m_toCombo);
    m_fromCombo->clear();
    m_toCombo->clear();
    const SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (m_autoCloseCheck) {
        QSignalBlocker block(m_autoCloseCheck);
        const bool method = p && p->kind == PlanKind::Method;
        m_autoCloseCheck->setEnabled(method);
        m_autoCloseCheck->setChecked(method && p->autoClose);
    }
    if (!p || p->kind != PlanKind::Method) {
        m_fromCombo->setEnabled(false);
        m_toCombo->setEnabled(false);
        return;
    }
    for (const ClassroomLayout &cl : m_store->classroomLayouts()) {
        m_fromCombo->addItem(cl.name, cl.id);
        m_toCombo->addItem(cl.name, cl.id);
    }
    const int row = m_methodList ? m_methodList->currentRow() : -1;
    const bool valid = row >= 0 && row < p->methods.size();
    if (valid) {
        const SwapMethod &m = p->methods.at(row);
        const int fi = m_fromCombo->findData(m.fromLayoutId);
        m_fromCombo->setCurrentIndex(fi >= 0 ? fi : 0);
        const int ti = m_toCombo->findData(m.toLayoutId);
        m_toCombo->setCurrentIndex(ti >= 0 ? ti : 0);
    }
    const bool isAuto = valid && p->methods.at(row).autoClosing;
    m_fromCombo->setEnabled(valid && row == 0); // 仅第一个方法的「当前布局」可改
    m_toCombo->setEnabled(valid && !isAuto);    // 自动方法的下一个布局不可改
}

void SwapPage::rebuildTrace() {
    int canvasTrace = -1;
    const SwapPlan *p = m_store->swapPlan(currentPlanId());
    const bool method = p && p->kind == PlanKind::Method;

    if (!method || m_traceIndex < 0 || m_traceMethod < 0 ||
        m_traceMethod >= p->methods.size()) {
        if (m_traceLabel)
            m_traceLabel->setText(
                QStringLiteral("在画布上单击一个蓝色位点，即可追踪它沿方法链轮换的完整路径。"));
    } else {
        bool closed = false;
        const QList<QPair<QString, int>> path =
            tracePosition(p->methods, m_store->classroomLayouts(), m_traceMethod, m_traceIndex,
                          &closed);

        QStringList steps;
        for (const QPair<QString, int> &step : path) {
            const ClassroomLayout *cl =
                findClassroomLayout(m_store->classroomLayouts(), step.first);
            steps.append(QStringLiteral("%1·第%2号")
                             .arg(cl ? cl->name : QStringLiteral("?"))
                             .arg(step.second + 1));
        }
        if (m_traceLabel) {
            QString text = QStringLiteral("路径（共 %1 步）：%2")
                               .arg(steps.size())
                               .arg(steps.join(QStringLiteral(" → ")));
            if (closed)
                text += QStringLiteral("\n✓ 沿方法链走 %1 步后回到起点").arg(steps.size());
            else
                text += QStringLiteral("\n• 轨迹未走完：后面还有方法没连该位点的去向");
            m_traceLabel->setText(text);
        }

        // 画布高亮：当前显示方法的「当前层」在轨迹中的位点号。
        const int cur = m_methodList ? m_methodList->currentRow() : -1;
        if (cur >= 0 && cur < p->methods.size()) {
            const QString fromL = p->methods.at(cur).fromLayoutId;
            const int n = p->methods.size();
            const int d = ((cur - m_traceMethod) % n + n) % n;
            if (d < path.size() && path.at(d).first == fromL)
                canvasTrace = path.at(d).second;
        }
    }
    if (m_canvas)
        m_canvas->setTraceFromIndex(canvasTrace);
}

void SwapPage::updateStatus() {
    const SwapPlan *p = m_store->swapPlan(currentPlanId());
    if (!p) {
        m_statusLabel->setStyleSheet(QStringLiteral("padding:8px;border:1px solid palette(mid);"
                                                    "border-radius:6px;background:palette(base);"));
        m_statusLabel->setText(QStringLiteral("尚未选择换座方案。"));
        return;
    }
    const PlanCheck c = checkPlan(*p, m_store->classroomLayouts());
    if (c.ok) {
        m_statusLabel->setStyleSheet(QStringLiteral(
            "padding:8px;border:1px solid #7CC47F;border-radius:6px;background:#EAF7EB;"
            "color:#1E6B27;"));
        m_statusLabel->setText(QStringLiteral("✔ ") + c.hint);
    } else {
        m_statusLabel->setStyleSheet(QStringLiteral(
            "padding:8px;border:1px solid #E0A0A0;border-radius:6px;background:#FDECEC;"
            "color:#9B2C2C;"));
        m_statusLabel->setText(QStringLiteral("✘ ") + c.errors.join(QStringLiteral("；")));
    }
}
