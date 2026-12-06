/**
 * @file layoutrosterview.cpp
 * @brief 「布局与名单」合并视图实现。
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
#include "layoutrosterview.h"

#include "layoutrosterpresenter.h"

#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QVBoxLayout>

LayoutRosterView::LayoutRosterView(LayoutRosterPresenter *presenter, QWidget *parent)
    : QWidget(parent), m_presenter(presenter) {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto *splitter = new QSplitter(Qt::Horizontal, this);

    // ---------- 左：小组与属性 ----------
    auto *groupBox = new QGroupBox(QStringLiteral("小组"), splitter);
    auto *gl = new QVBoxLayout(groupBox);
    m_groupList = new QListWidget(groupBox);
    m_groupList->setEditTriggers(QAbstractItemView::DoubleClicked |
                                 QAbstractItemView::EditKeyPressed);
    gl->addWidget(m_groupList, 1);

    // 颜色 / 采用的布局 / 新增 / 删除 同一行。
    auto *groupRow = new QHBoxLayout();
    m_colorButton = new QPushButton(QStringLiteral(""/*"颜色"*/), groupBox);
    m_colorButton->setFixedSize(28,28);
    m_colorButton->setToolTip(QStringLiteral("选择小组颜色"));
    groupRow->addWidget(m_colorButton);

    m_layoutCombo = new QComboBox(groupBox);
    m_layoutCombo->setToolTip(QStringLiteral("采用的小组布局"));
    groupRow->addWidget(m_layoutCombo, 1);

    auto *addGroupBtn = new QPushButton(QStringLiteral("+"), groupBox);
    addGroupBtn->setToolTip(QStringLiteral("新增小组"));
    addGroupBtn->setFixedWidth(28);
    auto *delGroupBtn = new QPushButton(QStringLiteral("-"), groupBox);
    delGroupBtn->setToolTip(QStringLiteral("删除小组"));
    delGroupBtn->setFixedWidth(28);
    groupRow->addWidget(addGroupBtn);
    groupRow->addWidget(delGroupBtn);
    gl->addLayout(groupRow);
    splitter->addWidget(groupBox);

    // ---------- 中：名单与成员分配 ----------
    auto *rosterBox = new QGroupBox(QStringLiteral("名单（成员分配）"), splitter);
    auto *rl = new QVBoxLayout(rosterBox);
    auto *lists = new QHBoxLayout();
    auto *unassignedBox = new QVBoxLayout();
    unassignedBox->addWidget(new QLabel(QStringLiteral("未分配"), rosterBox));
    m_unassignedList = new QListWidget(rosterBox);
    m_unassignedList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    unassignedBox->addWidget(m_unassignedList, 1);
    lists->addLayout(unassignedBox, 1);

    auto *mid = new QVBoxLayout();
    mid->addStretch();
    auto *addMemberBtn = new QPushButton(QStringLiteral("加入 →"), rosterBox);
    auto *removeMemberBtn = new QPushButton(QStringLiteral("← 移出"), rosterBox);
    mid->addWidget(addMemberBtn);
    mid->addWidget(removeMemberBtn);
    mid->addStretch();
    lists->addLayout(mid, 0);

    auto *assignedBox = new QVBoxLayout();
    assignedBox->addWidget(new QLabel(QStringLiteral("本组成员"), rosterBox));
    m_assignedList = new QListWidget(rosterBox);
    m_assignedList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    assignedBox->addWidget(m_assignedList, 1);
    lists->addLayout(assignedBox, 1);
    rl->addLayout(lists, 1);

    auto *rosterOps = new QHBoxLayout();
    auto *autoBtn = new QPushButton(QStringLiteral("自动均分"), rosterBox);
    rosterOps->addWidget(autoBtn);
    rosterOps->addStretch();
    rl->addLayout(rosterOps);
    splitter->addWidget(rosterBox);

    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 3);
    root->addWidget(splitter, 1);

    connect(m_groupList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *, QListWidgetItem *) { onGroupSelected(); });
    // 双击组名直接改名。
    connect(m_groupList, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        if (m_loading || !item)
            return;
        const QString id = item->data(Qt::UserRole).toString();
        const QString name = item->text().trimmed();
        if (id.isEmpty() || name.isEmpty())
            return;
        if (m_presenter->groupNames().value(m_presenter->groupIds().indexOf(id)) == name)
            return;
        m_presenter->renameGroup(id, name);
    });
    connect(m_colorButton, &QPushButton::clicked, this, &LayoutRosterView::pickColor);
    connect(m_layoutCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_loading || index < 0)
            return;
        m_presenter->setGroupLayout(currentGroupId(),
                                    m_layoutCombo->itemData(index).toString());
    });
    connect(addGroupBtn, &QPushButton::clicked, m_presenter, &LayoutRosterPresenter::addGroup);
    connect(delGroupBtn, &QPushButton::clicked, this, [this]() {
        const QString id = currentGroupId();
        if (id.isEmpty())
            return;
        if (QMessageBox::question(this, QStringLiteral("确认"),
                                  QStringLiteral("删除该小组？（成员将变为未分配）")) !=
            QMessageBox::Yes)
            return;
        m_presenter->removeGroup(id);
    });

    connect(addMemberBtn, &QPushButton::clicked, this, &LayoutRosterView::addMembers);
    connect(removeMemberBtn, &QPushButton::clicked, this, &LayoutRosterView::removeMembers);
    connect(autoBtn, &QPushButton::clicked, m_presenter,
            &LayoutRosterPresenter::autoSplitMembers);

    connect(m_presenter, &LayoutRosterPresenter::groupsChanged, this,
            &LayoutRosterView::refreshGroups);
    connect(m_presenter, &LayoutRosterPresenter::membersChanged, this,
            &LayoutRosterView::refreshMembers);
    connect(m_presenter, &LayoutRosterPresenter::groupLayoutsChanged, this,
            &LayoutRosterView::refreshGroups);

    refreshGroups();
    refreshMembers();
}

QString LayoutRosterView::currentGroupId() const {
    if (QListWidgetItem *item = m_groupList->currentItem())
        return item->data(Qt::UserRole).toString();
    return QString();
}

void LayoutRosterView::refreshGroups() {
    if (m_loading)
        return;
    m_loading = true;
    const QString keep = currentGroupId();
    const QSignalBlocker blocker(m_groupList);
    m_groupList->clear();
    const QStringList ids = m_presenter->groupIds();
    const QStringList names = m_presenter->groupNames();
    for (int i = 0; i < ids.size(); ++i) {
        auto *item = new QListWidgetItem(names.at(i), m_groupList);
        item->setData(Qt::UserRole, ids.at(i));
        item->setFlags(item->flags() | Qt::ItemIsEditable);
        item->setForeground(QColor(m_presenter->groupColor(ids.at(i))));
    }
    int row = 0;
    for (int i = 0; i < m_groupList->count(); ++i)
        if (m_groupList->item(i)->data(Qt::UserRole).toString() == keep) {
            row = i;
            break;
        }
    if (m_groupList->count() > 0)
        m_groupList->setCurrentRow(row);

    const QSignalBlocker comboBlock(m_layoutCombo);
    m_layoutCombo->clear();
    const QStringList glIds = m_presenter->groupLayoutIds();
    const QStringList glNames = m_presenter->groupLayoutNames();
    for (int i = 0; i < glIds.size(); ++i)
        m_layoutCombo->addItem(glNames.at(i), glIds.at(i));
    if (!ids.isEmpty())
        m_layoutCombo->setCurrentIndex(
            m_layoutCombo->findData(m_presenter->groupLayoutId(ids.value(row))));
    m_loading = false;
    onGroupSelected();
}

void LayoutRosterView::onGroupSelected() {
    if (m_loading)
        return;
    const QString id = currentGroupId();
    m_loading = true;
    if (id.isEmpty()) {
        //m_colorButton->setText(QStringLiteral("颜色"));
        m_colorButton->setStyleSheet(QString());
    } else {
        const int idx = m_presenter->groupIds().indexOf(id);
        if (idx >= 0) {
            const QString color = m_presenter->groupColor(id);
            //m_colorButton->setText(QStringLiteral("颜色"));
            m_colorButton->setStyleSheet(
                QStringLiteral("background:%1;color:#FFFFFF;border:1px solid rgba(0,0,0,40);")
                    .arg(color));
            const int comboIdx = m_layoutCombo->findData(m_presenter->groupLayoutId(id));
            if (comboIdx >= 0)
                m_layoutCombo->setCurrentIndex(comboIdx);
        }
    }
    m_loading = false;
    refreshMembers();
}

void LayoutRosterView::refreshMembers() {
    const QString groupId = currentGroupId();
    QStringList selUnassigned;
    for (QListWidgetItem *it : m_unassignedList->selectedItems())
        selUnassigned << it->data(Qt::UserRole).toString();
    QStringList selAssigned;
    for (QListWidgetItem *it : m_assignedList->selectedItems())
        selAssigned << it->data(Qt::UserRole).toString();

    const QSignalBlocker b1(m_unassignedList);
    const QSignalBlocker b2(m_assignedList);
    m_unassignedList->clear();
    m_assignedList->clear();

    for (const QString &pid : m_presenter->unassignedIds()) {
        auto *item = new QListWidgetItem(m_presenter->personName(pid).value(0),
                                         m_unassignedList);
        item->setData(Qt::UserRole, pid);
        if (selUnassigned.contains(pid))
            item->setSelected(true);
    }
    if (!groupId.isEmpty()) {
        for (const QString &pid : m_presenter->memberIds(groupId)) {
            auto *item = new QListWidgetItem(m_presenter->personName(pid).value(0),
                                             m_assignedList);
            item->setData(Qt::UserRole, pid);
            if (selAssigned.contains(pid))
                item->setSelected(true);
        }
    }
}

void LayoutRosterView::pickColor() {
    const QString id = currentGroupId();
    if (id.isEmpty())
        return;
    const QColor c = QColorDialog::getColor(QColor(m_presenter->groupColor(id)), this,
                                            QStringLiteral("选择小组颜色"));
    if (c.isValid())
        m_presenter->setGroupColor(id, c.name());
}

void LayoutRosterView::addMembers() {
    const QString gid = currentGroupId();
    if (gid.isEmpty())
        return;
    QStringList ids;
    for (QListWidgetItem *item : m_unassignedList->selectedItems())
        ids << item->data(Qt::UserRole).toString();
    m_presenter->assignMembers(ids, gid);
}

void LayoutRosterView::removeMembers() {
    QStringList ids;
    for (QListWidgetItem *item : m_assignedList->selectedItems())
        ids << item->data(Qt::UserRole).toString();
    m_presenter->unassignMembers(ids);
}
