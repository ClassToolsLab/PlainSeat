/**
 * @file layoutpage.cpp
 * @brief 「布局」页实现。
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
#include "layoutpage.h"

#include "classroomlayouteditor.h"
#include "layoutrosterpresenter.h"
#include "plainseatstore.h"
#include "seatcanvas.h"

#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QVBoxLayout>

LayoutPage::LayoutPage(PlainSeatStore *store, QWidget *parent)
    : QWidget(parent), m_store(store) {
    m_presenter = new LayoutRosterPresenter(store, this);

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(8);

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(buildPositionSection(splitter));
    splitter->addWidget(buildGroupSection(splitter));
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    root->addWidget(splitter, 1);

    connect(m_presenter, &LayoutRosterPresenter::groupLayoutsChanged, this,
            &LayoutPage::refreshGroupLayouts);
    if (m_canvas) {
        connect(m_canvas, &SeatCanvas::layoutEdited, m_presenter,
                &LayoutRosterPresenter::commitGroupLayoutGeometry);
    }

    refreshGroupLayouts();
}

QWidget *LayoutPage::buildPositionSection(QWidget *parent) {
    auto *box = new QGroupBox(QStringLiteral("位置布局（仅位点）"), parent);
    auto *v = new QVBoxLayout(box);
    // 复用教室布局编辑器：内部自带画布与控制面板。
    auto *editor = new ClassroomLayoutEditor(m_store, nullptr, box);
    v->addWidget(editor, 1);
    return box;
}

QWidget *LayoutPage::buildGroupSection(QWidget *parent) {
    auto *box = new QGroupBox(QStringLiteral("小组布局（等大桌子）"), parent);
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(6, 6, 6, 6);
    v->setSpacing(4);

    // 画布在上，控制面板压缩到下方，尽量把空间留给画布。
    m_canvas = new SeatCanvas(m_store, box);
    m_canvas->setMode(SeatCanvas::GroupLayoutEdit);
    v->addWidget(m_canvas, 1);

    m_groupLayoutList = new QListWidget(box);
    m_groupLayoutList->setMaximumHeight(90);
    v->addWidget(m_groupLayoutList);

    auto *nameRow = new QHBoxLayout();
    nameRow->setSpacing(4);
    m_nameEdit = new QLineEdit(box);
    m_nameEdit->setPlaceholderText(QStringLiteral("布局名"));
    auto *renameBtn = new QPushButton(QStringLiteral("应用名"), box);
    nameRow->addWidget(m_nameEdit, 1);
    nameRow->addWidget(renameBtn);
    v->addLayout(nameRow);

    auto *ops = new QHBoxLayout();
    ops->setSpacing(4);
    auto *newBtn = new QPushButton(QStringLiteral("新建"), box);
    auto *delBtn = new QPushButton(QStringLiteral("删除"), box);
    ops->addWidget(newBtn);
    ops->addWidget(delBtn);
    ops->addStretch();
    v->addLayout(ops);

    connect(m_groupLayoutList, &QListWidget::currentRowChanged, this,
            [this](int) { onGroupLayoutSelected(); });
    connect(renameBtn, &QPushButton::clicked, this, [this]() {
        m_presenter->renameGroupLayout(currentGroupLayoutId(), m_nameEdit->text());
    });
    connect(m_nameEdit, &QLineEdit::returnPressed, this, [this]() {
        m_presenter->renameGroupLayout(currentGroupLayoutId(), m_nameEdit->text());
    });
    connect(newBtn, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        const QString name = QInputDialog::getText(
            this, QStringLiteral("新建小组布局"), QStringLiteral("布局名："),
            QLineEdit::Normal,
            QStringLiteral("布局%1").arg(m_groupLayoutList->count() + 1), &ok);
        if (!ok)
            return;
        m_presenter->addGroupLayout(name, 2, 2, false);
        if (m_groupLayoutList->count() > 0)
            m_groupLayoutList->setCurrentRow(m_groupLayoutList->count() - 1);
    });
    connect(delBtn, &QPushButton::clicked, this, [this]() {
        const QString id = currentGroupLayoutId();
        if (id.isEmpty())
            return;
        if (m_store->groupLayouts().size() <= 1) {
            QMessageBox::information(this, QStringLiteral("提示"),
                                     QStringLiteral("至少需要保留一个小组布局。"));
            return;
        }
        m_presenter->removeGroupLayout(id);
    });
    return box;
}

QString LayoutPage::currentGroupLayoutId() const {
    if (QListWidgetItem *item = m_groupLayoutList->currentItem())
        return item->data(Qt::UserRole).toString();
    return QString();
}

void LayoutPage::refreshGroupLayouts() {
    if (!m_groupLayoutList || m_loading)
        return;
    m_loading = true;
    const QString keep = currentGroupLayoutId();

    const QSignalBlocker blocker(m_groupLayoutList);
    m_groupLayoutList->clear();
    for (int i = 0; i < m_store->groupLayouts().size(); ++i) {
        const plainseat::GroupLayout &l = m_store->groupLayouts().at(i);
        auto *item = new QListWidgetItem(l.name, m_groupLayoutList);
        item->setData(Qt::UserRole, l.id);
    }
    int row = 0;
    for (int i = 0; i < m_groupLayoutList->count(); ++i)
        if (m_groupLayoutList->item(i)->data(Qt::UserRole).toString() == keep) {
            row = i;
            break;
        }
    if (m_groupLayoutList->count() > 0)
        m_groupLayoutList->setCurrentRow(row);
    m_loading = false;

    onGroupLayoutSelected();
}

void LayoutPage::onGroupLayoutSelected() {
    if (!m_canvas)
        return;
    const QString id = currentGroupLayoutId();
    if (const plainseat::GroupLayout *l = m_store->groupLayout(id))
        m_nameEdit->setText(l->name);
    else
        m_nameEdit->clear();
    m_canvas->setGroupLayoutId(id);
    m_canvas->reload();
}
