/**
 * @file classroomlayouteditor.cpp
 * @brief 教室布局编辑器实现。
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
#include "classroomlayouteditor.h"

#include "plainseatstore.h"
#include "seatcanvas.h"

#include <QAbstractItemModel>
#include <QCheckBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

using namespace plainseat;

ClassroomLayoutEditor::ClassroomLayoutEditor(PlainSeatStore *store, SeatCanvas *canvas,
                                             QWidget *parent)
    : QWidget(parent), m_store(store), m_canvas(canvas) {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(4);
    if (!m_canvas) {
        // 没有外部画布时内建一个画布，使编辑器可以独立放在右侧属性面板里。
        m_canvas = new SeatCanvas(store, this);
        root->addWidget(m_canvas, 1);
    }
    if (m_canvas)
        m_canvas->setMode(SeatCanvas::ClassroomEdit);

    auto *box = new QGroupBox(QStringLiteral("教室布局（图层，只显示位点）"), this);
    auto *bv = new QVBoxLayout(box);
    bv->setContentsMargins(6, 6, 6, 6);
    bv->setSpacing(4);

    m_list = new QListWidget(box);
    // 列表只用于切换与排序，限高把空间尽量留给画布。
    m_list->setMaximumHeight(90);
    // 布局顺序直接在列表里拖动调整。
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setDefaultDropAction(Qt::MoveAction);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    bv->addWidget(m_list);

    auto *nameRow = new QHBoxLayout();
    nameRow->setSpacing(4);
    m_nameEdit = new QLineEdit(box);
    m_nameEdit->setPlaceholderText(QStringLiteral("教室布局名"));
    auto *renameBtn = new QPushButton(QStringLiteral("应用名"), box);
    nameRow->addWidget(m_nameEdit, 1);
    nameRow->addWidget(renameBtn);
    bv->addLayout(nameRow);

    // 密度优先：新建/删除/添加/删除位点合并在同一行。
    auto *opsRow = new QHBoxLayout();
    opsRow->setSpacing(4);
    auto *newBtn = new QPushButton(QStringLiteral("新建"), box);
    auto *delBtn = new QPushButton(QStringLiteral("删除"), box);
    auto *addSlotBtn = new QPushButton(QStringLiteral("添加位置"), box);
    auto *delSlotBtn = new QPushButton(QStringLiteral("删除位置"), box);
    opsRow->addWidget(newBtn);
    opsRow->addWidget(delBtn);
    opsRow->addWidget(addSlotBtn);
    opsRow->addWidget(delSlotBtn);
    bv->addLayout(opsRow);

    // 教室大小以「桌子」为单位：a×b 个格子（a、b 为桌子大小的倍数）。
    auto *sizeRow = new QHBoxLayout();
    sizeRow->setSpacing(4);
    sizeRow->addWidget(new QLabel(QStringLiteral("教室大小"), box));
    m_widthSpin = new QSpinBox(box);
    m_widthSpin->setRange(1, 60);
    m_widthSpin->setToolTip(QStringLiteral("宽（桌子个数）"));
    m_heightSpin = new QSpinBox(box);
    m_heightSpin->setRange(1, 60);
    m_heightSpin->setToolTip(QStringLiteral("高（桌子个数）"));
    sizeRow->addWidget(m_widthSpin);
    sizeRow->addWidget(new QLabel(QStringLiteral("×"), box));
    sizeRow->addWidget(m_heightSpin);
    m_gridCheck = new QCheckBox(QStringLiteral("网格"), box);
    m_gridCheck->setToolTip(QStringLiteral("位点吸附到桌子格点"));
    sizeRow->addWidget(m_gridCheck);
    sizeRow->addStretch();
    bv->addLayout(sizeRow);

    root->addWidget(box, 0);

    auto *hint = new QLabel(
        QStringLiteral("在画布上拖动位点排布；框选可多选后整体平移。"), this);
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color:#6B7280;"));
    root->addWidget(hint);

    connect(m_list, &QListWidget::currentRowChanged, this,
            &ClassroomLayoutEditor::onClassroomRowChanged);
    connect(renameBtn, &QPushButton::clicked, this, &ClassroomLayoutEditor::onRename);
    connect(m_nameEdit, &QLineEdit::returnPressed, this, &ClassroomLayoutEditor::onRename);
    connect(newBtn, &QPushButton::clicked, this, &ClassroomLayoutEditor::onAdd);
    connect(delBtn, &QPushButton::clicked, this, &ClassroomLayoutEditor::onRemove);
    // 拖动排序后同步到数据层。
    connect(m_list->model(), &QAbstractItemModel::rowsMoved, this,
            &ClassroomLayoutEditor::onRowsMoved);
    connect(m_widthSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &ClassroomLayoutEditor::onClassroomSizeChanged);
    connect(m_heightSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &ClassroomLayoutEditor::onClassroomSizeChanged);
    connect(m_gridCheck, &QCheckBox::toggled, m_canvas, &SeatCanvas::setGridEnabled);
    connect(addSlotBtn, &QPushButton::clicked, this, &ClassroomLayoutEditor::onAddSlot);
    connect(delSlotBtn, &QPushButton::clicked, this, &ClassroomLayoutEditor::onRemoveSlot);

    // 画布内的直接编辑：落盘并广播 layoutChanged，让其它页面重绘但不打断当前拖拽。
    connect(m_canvas, &SeatCanvas::classroomEdited, this,
            [this]() { m_store->commitLayoutGeometry(); });
    connect(m_store, &PlainSeatStore::dataChanged, this, &ClassroomLayoutEditor::refresh);

    refresh();
}

QString ClassroomLayoutEditor::currentClassroomId() const {
    if (QListWidgetItem *item = m_list->currentItem())
        return item->data(Qt::UserRole).toString();
    return QString();
}

void ClassroomLayoutEditor::setClassroomId(const QString &id) {
    if (id.isEmpty() || !m_canvas)
        return;
    if (currentClassroomId() == id)
        return;
    selectClassroomRow(id);
    if (currentClassroomId() != id) {
        m_canvas->setClassroomLayoutId(id);
        m_canvas->reload();
    }
}

void ClassroomLayoutEditor::selectClassroomRow(const QString &id) {    for (int i = 0; i < m_list->count(); ++i) {
        if (m_list->item(i)->data(Qt::UserRole).toString() == id) {
            m_list->setCurrentRow(i);
            return;
        }
    }
}

void ClassroomLayoutEditor::refresh() {
    if (m_loading)
        return;
    m_loading = true;

    // 保留正在编辑的布局；它可能不是「当前排布」使用的布局。
    const QString keep = currentClassroomId();
    {
        QSignalBlocker block(m_list);
        m_list->clear();
        const QString active = m_store->activeClassroomLayoutId();
        for (int i = 0; i < m_store->classroomLayouts().size(); ++i) {
            const ClassroomLayout &c = m_store->classroomLayouts().at(i);
            QString label = QStringLiteral("%1. %2").arg(i + 1).arg(c.name);
            if (c.id == active)
                label += QStringLiteral("（当前）");
            auto *item = new QListWidgetItem(label, m_list);
            item->setData(Qt::UserRole, c.id);
        }
        int row = 0;
        for (int i = 0; i < m_list->count(); ++i) {
            const QString id = m_list->item(i)->data(Qt::UserRole).toString();
            if (id == keep || (keep.isEmpty() && id == active)) {
                row = i;
                break;
            }
        }
        if (m_list->count() > 0)
            m_list->setCurrentRow(row);
    }

    if (const ClassroomLayout *cl = m_store->classroomLayout(currentClassroomId())) {
        const int desk = qMax(1, cl->deskSize);
        m_widthSpin->setValue(qMax(1, qRound(cl->width / desk)));
        m_heightSpin->setValue(qMax(1, qRound(cl->height / desk)));
        m_nameEdit->setText(cl->name);
    } else {
        m_nameEdit->clear();
    }

    m_canvas->setClassroomLayoutId(currentClassroomId());
    m_canvas->reload();

    m_loading = false;
}

void ClassroomLayoutEditor::onClassroomRowChanged() {
    if (m_loading)
        return;
    const QString id = currentClassroomId();
    if (id.isEmpty())
        return;
    // 仅切换「正在编辑的布局」，不改变当前排布使用的活动布局。
    const ClassroomLayout *cl = m_store->classroomLayout(id);
    if (cl) {
        m_loading = true;
        const int desk = qMax(1, cl->deskSize);
        m_widthSpin->setValue(qMax(1, qRound(cl->width / desk)));
        m_heightSpin->setValue(qMax(1, qRound(cl->height / desk)));
        m_nameEdit->setText(cl->name);
        m_loading = false;
    }
    m_canvas->setClassroomLayoutId(id);
    m_canvas->reload();
}

void ClassroomLayoutEditor::onRename() {
    ClassroomLayout *cl = m_store->classroomLayout(currentClassroomId());
    if (!cl)
        return;
    const QString name = m_nameEdit->text().trimmed();
    if (name.isEmpty() || name == cl->name)
        return;
    cl->name = name;
    m_store->persistAndNotify();
}

void ClassroomLayoutEditor::onAdd() {
    ClassroomLayout c;
    c.id = PlainSeatStore::newId(QStringLiteral("cl"));
    c.name = QStringLiteral("布局%1").arg(m_store->classroomLayouts().size() + 1);
    m_store->classroomLayouts().append(c);
    // 新增布局只进入编辑列表，不自动切换当前排布。
    m_store->persistAndNotify();
    selectClassroomRow(c.id);
}

void ClassroomLayoutEditor::onRemove() {
    const QString id = currentClassroomId();
    if (id.isEmpty())
        return;
    QString error;
    if (!m_store->removeClassroomLayout(id, &error)) {
        QMessageBox::information(this, QStringLiteral("提示"), error);
        return;
    }
    selectClassroomRow(m_store->activeClassroomLayoutId());
}

void ClassroomLayoutEditor::onRowsMoved() {
    if (m_loading)
        return;
    QList<ClassroomLayout> &list = m_store->classroomLayouts();
    QHash<QString, ClassroomLayout> byId;
    for (const ClassroomLayout &c : list)
        byId.insert(c.id, c);
    QList<ClassroomLayout> reordered;
    reordered.reserve(list.size());
    for (int i = 0; i < m_list->count(); ++i) {
        const QString id = m_list->item(i)->data(Qt::UserRole).toString();
        if (byId.contains(id))
            reordered.append(byId.value(id));
    }
    if (reordered.size() != list.size())
        return;
    list = reordered;
    const QString keep = currentClassroomId();
    m_store->persistAndNotify();
    selectClassroomRow(keep);
}

void ClassroomLayoutEditor::onClassroomSizeChanged() {
    if (m_loading)
        return;
    if (ClassroomLayout *cl = m_store->classroomLayout(currentClassroomId())) {
        // 桌子大小固定，教室大小按「桌子」为单位换算。
        const int desk = qMax(1, cl->deskSize);
        cl->width = m_widthSpin->value() * desk;
        cl->height = m_heightSpin->value() * desk;
        m_store->commitLayoutGeometry();
        m_canvas->reload();
    }
}

void ClassroomLayoutEditor::onAddSlot() {
    ClassroomLayout *cl = m_store->classroomLayout(currentClassroomId());
    if (!cl)
        return;
    Slot s;
    s.id = PlainSeatStore::newId(QStringLiteral("s"));
    if (m_canvas->gridEnabled() && cl->deskSize > 0) {
        // 网格模式下新位点也落在格点上：先取中心最近格点，被占用则找第一个空格点。
        const double step = cl->deskSize;
        const int cols = int(cl->width / step);
        const int rows = int(cl->height / step);
        auto occupied = [cl, step](int col, int row) {
            for (const Slot &t : cl->positions)
                if (qRound(t.x / step) == col && qRound(t.y / step) == row)
                    return true;
            return false;
        };
        int col = qBound(0, qRound(cl->width / 2.0 / step), cols);
        int row = qBound(0, qRound(cl->height / 2.0 / step), rows);
        if (occupied(col, row)) {
            bool found = false;
            for (int r = 0; r <= rows && !found; ++r)
                for (int c = 0; c <= cols && !found; ++c)
                    if (!occupied(c, r)) {
                        col = c;
                        row = r;
                        found = true;
                    }
        }
        s.x = col * step;
        s.y = row * step;
    } else {
        s.x = cl->width / 2.0;
        s.y = cl->height / 2.0;
    }
    cl->positions.append(s);
    m_store->commitClassroomLayouts();
    m_store->reconcileAssignment();
    m_store->commitState();
    m_store->notifyChanged();
}

void ClassroomLayoutEditor::onRemoveSlot() {
    ClassroomLayout *cl = m_store->classroomLayout(currentClassroomId());
    if (!cl)
        return;
    const int idx = m_canvas->selectedSlotIndex();
    if (idx < 0 || idx >= cl->positions.size()) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先在画布中点击选中一个位置。"));
        return;
    }
    m_store->removeSlotAt(cl->id, idx);
}

void ClassroomLayoutEditor::onSave() {
    m_store->persistAndNotify();
}
