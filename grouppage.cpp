/**
 * @file grouppage.cpp
 * @brief 小组名单页实现。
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
#include "grouppage.h"

#include "plainseatstore.h"

#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

using namespace plainseat;

GroupPage::GroupPage(PlainSeatStore *store, QWidget *parent)
    : QWidget(parent), m_store(store) {
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(16);

    // 左：小组列表与属性。
    auto *left = new QVBoxLayout();
    left->addWidget(new QLabel(QStringLiteral("小组"), this));
    m_groupList = new QListWidget(this);
    left->addWidget(m_groupList, 1);

    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setPlaceholderText(QStringLiteral("组名"));
    left->addWidget(m_nameEdit);

    auto *renameBtn = new QPushButton(QStringLiteral("应用组名"), this);
    left->addWidget(renameBtn);

    m_colorButton = new QPushButton(QStringLiteral("颜色"), this);
    left->addWidget(m_colorButton);

    left->addWidget(new QLabel(QStringLiteral("采用的小组布局"), this));
    m_layoutCombo = new QComboBox(this);
    left->addWidget(m_layoutCombo);

    auto *addBtn = new QPushButton(QStringLiteral("新增小组"), this);
    auto *removeBtn = new QPushButton(QStringLiteral("删除小组"), this);
    left->addWidget(addBtn);
    left->addWidget(removeBtn);
    root->addLayout(left, 0);

    // 右：成员归属。
    auto *right = new QVBoxLayout();
    right->addWidget(new QLabel(QStringLiteral("成员分配"), this));
    auto *lists = new QHBoxLayout();

    auto *unassignedBox = new QVBoxLayout();
    unassignedBox->addWidget(new QLabel(QStringLiteral("未分配"), this));
    m_unassigned = new QListWidget(this);
    m_unassigned->setSelectionMode(QAbstractItemView::ExtendedSelection);
    unassignedBox->addWidget(m_unassigned, 1);
    lists->addLayout(unassignedBox, 1);

    auto *mid = new QVBoxLayout();
    mid->addStretch();
    auto *addMemberBtn = new QPushButton(QStringLiteral("加入 →"), this);
    auto *removeMemberBtn = new QPushButton(QStringLiteral("← 移出"), this);
    mid->addWidget(addMemberBtn);
    mid->addWidget(removeMemberBtn);
    mid->addStretch();
    lists->addLayout(mid, 0);

    auto *assignedBox = new QVBoxLayout();
    assignedBox->addWidget(new QLabel(QStringLiteral("本组成员"), this));
    m_assigned = new QListWidget(this);
    m_assigned->setSelectionMode(QAbstractItemView::ExtendedSelection);
    assignedBox->addWidget(m_assigned, 1);
    lists->addLayout(assignedBox, 1);
    right->addLayout(lists, 1);

    auto *btns = new QHBoxLayout();
    auto *autoBtn = new QPushButton(QStringLiteral("自动均分"), this);
    auto *saveBtn = new QPushButton(QStringLiteral("保存"), this);
    btns->addWidget(autoBtn);
    btns->addStretch();
    btns->addWidget(saveBtn);
    right->addLayout(btns);
    root->addLayout(right, 1);

    connect(m_groupList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *, QListWidgetItem *) { onGroupSelected(); });
    connect(renameBtn, &QPushButton::clicked, this, &GroupPage::onRename);
    connect(m_colorButton, &QPushButton::clicked, this, &GroupPage::onPickColor);
    connect(m_layoutCombo, &QComboBox::currentIndexChanged, this,
            &GroupPage::onLayoutChanged);
    connect(addBtn, &QPushButton::clicked, this, &GroupPage::onAdd);
    connect(removeBtn, &QPushButton::clicked, this, &GroupPage::onRemove);
    connect(addMemberBtn, &QPushButton::clicked, this, &GroupPage::onAddMembers);
    connect(removeMemberBtn, &QPushButton::clicked, this, &GroupPage::onRemoveMembers);
    connect(autoBtn, &QPushButton::clicked, this, &GroupPage::onAutoSplit);
    connect(saveBtn, &QPushButton::clicked, this, &GroupPage::onSave);

    connect(m_store, &PlainSeatStore::dataChanged, this, &GroupPage::refresh);
    refresh();
}

QString GroupPage::currentGroupId() const {
    if (QListWidgetItem *item = m_groupList->currentItem())
        return item->data(Qt::UserRole).toString();
    return QString();
}

void GroupPage::refresh() {
    if (m_loading)
        return;
    m_loading = true;
    const QString keep = currentGroupId();

    m_groupList->clear();
    for (const Group &g : m_store->groups()) {
        auto *item = new QListWidgetItem(g.name, m_groupList);
        item->setData(Qt::UserRole, g.id);
        item->setForeground(QColor(g.color));
    }

    m_layoutCombo->clear();
    for (const GroupLayout &l : m_store->groupLayouts())
        m_layoutCombo->addItem(l.name, l.id);

    // 恢复选择。
    for (int i = 0; i < m_groupList->count(); ++i) {
        if (m_groupList->item(i)->data(Qt::UserRole).toString() == keep) {
            m_groupList->setCurrentRow(i);
            break;
        }
    }
    if (m_groupList->currentRow() < 0 && m_groupList->count() > 0)
        m_groupList->setCurrentRow(0);

    m_loading = false;
    onGroupSelected();
    rebuildMembers();
}

void GroupPage::onGroupSelected() {
    if (m_loading)
        return;
    const QString id = currentGroupId();
    const Group *g = m_store->group(id);
    if (!g)
        return;
    m_nameEdit->setText(g->name);
    m_pendingColor = QColor(g->color);
    m_colorButton->setStyleSheet(
        QStringLiteral("background:%1;color:#FFFFFF;").arg(g->color));
    m_colorButton->setText(g->color);
    m_loading = true;
    const int idx = m_layoutCombo->findData(g->layoutId);
    m_layoutCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    m_loading = false;
    rebuildMembers();
}

void GroupPage::rebuildMembers() {
    const QString groupId = currentGroupId();
    // 刷新时保留两个成员列表的选中项，避免被其它页面的数据变更清空。
    QStringList selUnassigned;
    for (QListWidgetItem *it : m_unassigned->selectedItems())
        selUnassigned << it->data(Qt::UserRole).toString();
    QStringList selAssigned;
    for (QListWidgetItem *it : m_assigned->selectedItems())
        selAssigned << it->data(Qt::UserRole).toString();

    m_unassigned->clear();
    m_assigned->clear();
    for (const Person &p : m_store->people()) {
        auto *item = new QListWidgetItem(p.name);
        item->setData(Qt::UserRole, p.id);
        if (p.groupId == groupId)
            m_assigned->addItem(item);
        else if (p.groupId.isEmpty())
            m_unassigned->addItem(item);
    }

    for (int i = 0; i < m_unassigned->count(); ++i)
        if (selUnassigned.contains(m_unassigned->item(i)->data(Qt::UserRole).toString()))
            m_unassigned->item(i)->setSelected(true);
    for (int i = 0; i < m_assigned->count(); ++i)
        if (selAssigned.contains(m_assigned->item(i)->data(Qt::UserRole).toString()))
            m_assigned->item(i)->setSelected(true);
}

void GroupPage::onAdd() {
    Group g;
    g.id = PlainSeatStore::newId(QStringLiteral("g"));
    g.name = QStringLiteral("第%1组").arg(m_store->groups().size() + 1);
    if (!m_store->groupLayouts().isEmpty())
        g.layoutId = m_store->groupLayouts().first().id;
    m_store->groups().append(g);
    m_store->persistAndNotify();
}

void GroupPage::onRemove() {
    const QString id = currentGroupId();
    if (id.isEmpty())
        return;
    if (QMessageBox::question(this, QStringLiteral("确认"),
                              QStringLiteral("删除该小组？（成员将变为未分配）")) !=
        QMessageBox::Yes)
        return;
    for (int i = 0; i < m_store->groups().size(); ++i) {
        if (m_store->groups().at(i).id == id) {
            m_store->groups().removeAt(i);
            break;
        }
    }
    for (Person &p : m_store->people())
        if (p.groupId == id)
            p.groupId.clear();
    // 小组数量变化后保留现有落座，只把未落座的小组补到空位。
    m_store->reconcileAssignmentAndNotify();
}

void GroupPage::onRename() {
    Group *g = m_store->group(currentGroupId());
    if (!g)
        return;
    const QString name = m_nameEdit->text().trimmed();
    if (name.isEmpty())
        return;
    g->name = name;
    m_store->persistAndNotify();
}

void GroupPage::onPickColor() {
    Group *g = m_store->group(currentGroupId());
    if (!g)
        return;
    const QColor c = QColorDialog::getColor(QColor(g->color), this,
                                            QStringLiteral("选择小组颜色"));
    if (!c.isValid())
        return;
    g->color = c.name();
    m_store->persistAndNotify();
}

void GroupPage::onLayoutChanged(int index) {
    if (m_loading || index < 0)
        return;
    Group *g = m_store->group(currentGroupId());
    if (!g)
        return;
    g->layoutId = m_layoutCombo->itemData(index).toString();
    m_store->persistAndNotify();
}

void GroupPage::onAddMembers() {
    const QString gid = currentGroupId();
    if (gid.isEmpty())
        return;
    for (QListWidgetItem *item : m_unassigned->selectedItems())
        m_store->assignPersonToGroup(item->data(Qt::UserRole).toString(), gid);
    m_store->persistAndNotify();
}

void GroupPage::onRemoveMembers() {
    for (QListWidgetItem *item : m_assigned->selectedItems())
        m_store->assignPersonToGroup(item->data(Qt::UserRole).toString(), QString());
    m_store->persistAndNotify();
}

void GroupPage::onAutoSplit() {
    if (m_store->groups().isEmpty() || m_store->people().isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先准备小组与人员名单。"));
        return;
    }
    const int n = m_store->groups().size();
    int k = 0;
    for (Person &p : m_store->people()) {
        p.groupId = m_store->groups().at(k % n).id;
        ++k;
    }
    m_store->persistAndNotify();
}

void GroupPage::onSave() {
    m_store->persistAndNotify();
}
