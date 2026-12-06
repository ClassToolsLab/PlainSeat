/**
 * @file rosterpage.cpp
 * @brief 人员名单页实现。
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
#include "rosterpage.h"

#include "plainseatstore.h"

#include "RosterCore/RosterStore.h"

#include <QComboBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QVBoxLayout>

using namespace plainseat;

namespace {
QString normalizeGender(const QString &raw) {
    const QString t = raw.trimmed().toLower();
    if (t.isEmpty())
        return QString();
    if (t.contains(QStringLiteral("男")) || t == QStringLiteral("m") ||
        t == QStringLiteral("1"))
        return QStringLiteral("男");
    if (t.contains(QStringLiteral("女")) || t == QStringLiteral("f") ||
        t == QStringLiteral("2"))
        return QStringLiteral("女");
    return raw.trimmed();
}

// PlainSeat 自己的小组归一化实现（与统一名单交换时使用）。
// 把「第一组」「第1组」「1」「第 1 组」「group1」等统一为 "1"，
// 无法识别的自定义组名原样返回。其它插件各自保留一份，不做共享。
int plainseatChineseNum(const QString &zh) {
    static const QString digits = QStringLiteral("零一二三四五六七八九");
    if (zh.isEmpty())
        return -1;
    const int tenPos = zh.indexOf(QChar(u'十'));
    if (tenPos >= 0) {
        const QString left = zh.left(tenPos);
        const QString right = zh.mid(tenPos + 1);
        const int tens = left.isEmpty() ? 1 : digits.indexOf(left.at(0));
        const int ones = right.isEmpty() ? 0 : digits.indexOf(right.at(0));
        if (tens < 0 || ones < 0)
            return -1;
        return tens * 10 + ones;
    }
    return digits.indexOf(zh.at(0));
}

QString normalizeGroupKey(const QString &raw) {
    const QString s = raw.trimmed();
    if (s.isEmpty())
        return QString();
    static const QRegularExpression reNumber(QStringLiteral("^[0-9]+$"));
    if (reNumber.match(s).hasMatch())
        return QString::number(s.toLongLong());
    static const QRegularExpression rePrefixed(
        QStringLiteral("^(?:第\\s*|group\\s*|grp\\s*|组\\s*)([0-9]+)\\s*(?:组)?$"),
        QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch m = rePrefixed.match(s);
    if (m.hasMatch())
        return QString::number(m.captured(1).toLongLong());
    static const QRegularExpression reZh(
        QStringLiteral("^第\\s*([零一二三四五六七八九十]+)\\s*组?$"));
    m = reZh.match(s);
    if (m.hasMatch()) {
        const int n = plainseatChineseNum(m.captured(1));
        if (n > 0)
            return QString::number(n);
    }
    return s;
}
} // namespace

RosterPage::RosterPage(PlainSeatStore *store, QWidget *parent)
    : QWidget(parent), m_store(store) {
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(16);

    // 左：批量录入。
    auto *left = new QVBoxLayout();
    auto *inputTitle = new QLabel(QStringLiteral("批量录入（每行一人，可写 姓名,性别）"), this);
    left->addWidget(inputTitle);
    m_input = new QPlainTextEdit(this);
    m_input->setPlaceholderText(QStringLiteral("张三\n李四,男\n王五，女"));
    left->addWidget(m_input, 1);
    auto *parseBtn = new QPushButton(QStringLiteral("解析并添加"), this);
    left->addWidget(parseBtn);
    root->addLayout(left, 0);

    // 右：名单表。
    auto *right = new QVBoxLayout();
    auto *tableTitle = new QLabel(QStringLiteral("人员名单"), this);
    tableTitle->setStyleSheet(QStringLiteral("font-weight:600;"));
    right->addWidget(tableTitle);
    m_table = new QTableWidget(0, 3, this);
    m_table->setHorizontalHeaderLabels(
        {QStringLiteral("姓名"), QStringLiteral("性别"), QStringLiteral("所属组")});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->verticalHeader()->setVisible(false);
    right->addWidget(m_table, 1);

    auto *btns = new QHBoxLayout();
    auto *addRowBtn = new QPushButton(QStringLiteral("添加空行"), this);
    auto *delRowBtn = new QPushButton(QStringLiteral("删除选中行"), this);
    auto *clearBtn = new QPushButton(QStringLiteral("清空名单"), this);
    auto *importRosterBtn = new QPushButton(QStringLiteral("从统一名单导入"), this);
    auto *exportRosterBtn = new QPushButton(QStringLiteral("导出到统一名单"), this);
    m_saveLabel = new QLabel(this);
    m_saveLabel->setStyleSheet(QStringLiteral("color:#6B7280;"));
    btns->addWidget(addRowBtn);
    btns->addWidget(delRowBtn);
    btns->addWidget(clearBtn);
    btns->addWidget(importRosterBtn);
    btns->addWidget(exportRosterBtn);
    btns->addStretch();
    btns->addWidget(m_saveLabel);
    right->addLayout(btns);
    root->addLayout(right, 1);

    connect(parseBtn, &QPushButton::clicked, this, &RosterPage::onParse);
    connect(addRowBtn, &QPushButton::clicked, this, &RosterPage::onAddRow);
    connect(delRowBtn, &QPushButton::clicked, this, &RosterPage::onRemoveRow);
    connect(clearBtn, &QPushButton::clicked, this, &RosterPage::onClear);
    connect(importRosterBtn, &QPushButton::clicked, this,
            &RosterPage::onImportFromSharedRoster);
    connect(exportRosterBtn, &QPushButton::clicked, this,
            &RosterPage::onExportToSharedRoster);

    connect(m_table, &QTableWidget::itemChanged, this, [this]() { scheduleCommit(); });

    m_commitTimer = new QTimer(this);
    m_commitTimer->setSingleShot(true);
    m_commitTimer->setInterval(250);
    connect(m_commitTimer, &QTimer::timeout, this, &RosterPage::commitFromTable);

    connect(m_store, &PlainSeatStore::dataChanged, this, &RosterPage::refresh);
    connect(m_store, &PlainSeatStore::dataChanged, this, [this]() {
        m_saveLabel->setText(QStringLiteral("已保存：%1").arg(
            QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"))));
    });
    m_saveLabel->setText(QStringLiteral("已保存：%1").arg(
        QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"))));
    refresh();
}

void RosterPage::scheduleCommit() {
    if (m_loading || !m_commitTimer)
        return;
    m_commitTimer->start();
}

void RosterPage::refresh() {
    if (m_loading)
        return;
    // 表格里还有未提交的编辑时不要重建，否则会被其它页面的刷新覆盖。
    if (m_commitTimer && m_commitTimer->isActive())
        return;
    m_loading = true;
    m_table->setRowCount(0);
    const QList<Person> &people = m_store->people();
    for (const Person &p : people) {
        const int row = m_table->rowCount();
        m_table->insertRow(row);

        auto *nameItem = new QTableWidgetItem(p.name);
        nameItem->setData(Qt::UserRole, p.id);
        m_table->setItem(row, 0, nameItem);
        m_table->setItem(row, 1, new QTableWidgetItem(p.gender));

        auto *combo = new QComboBox(m_table);
        combo->addItem(QStringLiteral("（未分组）"), QString());
        for (const Group &g : m_store->groups())
            combo->addItem(g.name, g.id);
        const int idx = combo->findData(p.groupId);
        combo->setCurrentIndex(idx >= 0 ? idx : 0);
        connect(combo, &QComboBox::currentIndexChanged, this, [this]() { scheduleCommit(); });
        m_table->setCellWidget(row, 2, combo);
    }
    m_loading = false;
}

void RosterPage::onParse() {
    const QString text = m_input->toPlainText();
    const QRegularExpression sep(QStringLiteral("[,，、\\t]+"));
    int added = 0;
    for (const QString &rawLine : text.split(QLatin1Char('\n'))) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty())
            continue;
        const QStringList parts = line.split(sep, Qt::SkipEmptyParts);
        if (parts.isEmpty())
            continue;
        Person p;
        p.id = PlainSeatStore::newId(QStringLiteral("p"));
        p.name = parts.first().trimmed();
        if (parts.size() > 1)
            p.gender = normalizeGender(parts.at(1));
        if (p.name.isEmpty())
            continue;
        m_store->people().append(p);
        ++added;
    }
    if (added == 0) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("没有解析到有效姓名。"));
        return;
    }
    m_store->persistAndNotify();
    m_input->clear();
}

void RosterPage::onAddRow() {
    const int row = m_table->rowCount();
    m_table->insertRow(row);
    auto *nameItem = new QTableWidgetItem(QString());
    nameItem->setData(Qt::UserRole, QString());
    m_table->setItem(row, 0, nameItem);
    m_table->setItem(row, 1, new QTableWidgetItem(QString()));
    auto *combo = new QComboBox(m_table);
    combo->addItem(QStringLiteral("（未分组）"), QString());
    for (const Group &g : m_store->groups())
        combo->addItem(g.name, g.id);
    connect(combo, &QComboBox::currentIndexChanged, this, [this]() { scheduleCommit(); });
    m_table->setCellWidget(row, 2, combo);
}

void RosterPage::onRemoveRow() {
    const int row = m_table->currentRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先选中一行。"));
        return;
    }
    m_table->removeRow(row);
    // 删除行需要立即同步到数据层，避免下次刷新把该人员又带回来。
    commitFromTable();
}

void RosterPage::onClear() {
    if (QMessageBox::question(this, QStringLiteral("确认"),
                              QStringLiteral("清空全部人员名单？")) != QMessageBox::Yes)
        return;
    m_store->people().clear();
    m_store->persistAndNotify();
}

void RosterPage::onSave() {
    if (m_commitTimer)
        m_commitTimer->stop();
    commitFromTable();
}

void RosterPage::commitFromTable() {
    if (m_loading)
        return;
    if (m_commitTimer)
        m_commitTimer->stop();

    m_loading = true; // 自身刷新跳过，其它页面照常同步
    QList<Person> people;
    for (int row = 0; row < m_table->rowCount(); ++row) {
        const QTableWidgetItem *nameItem = m_table->item(row, 0);
        if (!nameItem)
            continue;
        const QString name = nameItem->text().trimmed();
        if (name.isEmpty())
            continue;
        Person p;
        p.id = nameItem->data(Qt::UserRole).toString();
        if (p.id.isEmpty()) {
            p.id = PlainSeatStore::newId(QStringLiteral("p"));
            const_cast<QTableWidgetItem *>(nameItem)->setData(Qt::UserRole, p.id);
        }
        p.name = name;
        if (const QTableWidgetItem *gItem = m_table->item(row, 1))
            p.gender = gItem->text().trimmed();
        if (auto *combo = qobject_cast<QComboBox *>(m_table->cellWidget(row, 2)))
            p.groupId = combo->currentData().toString();
        people.append(p);
    }
    m_store->people() = people;
    m_store->commitPeople();
    m_loading = false;
}

void RosterPage::onImportFromSharedRoster() {
    QList<rt::Roster> rosters;
    if (!rt::RosterStore::loadAll(rosters) || rosters.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("统一名单为空或尚未创建，请先在「名单」插件中维护。"));
        return;
    }
    // 选择要导入哪一份统一名单
    QStringList names;
    for (const rt::Roster &r : rosters)
        names.append(r.name.trimmed().isEmpty() ? r.id : r.name);
    bool ok = false;
    const QString choice = QInputDialog::getItem(
        this, QStringLiteral("选择统一名单"), QStringLiteral("名单："), names, 0,
        false, &ok);
    if (!ok)
        return;
    rt::Roster roster = rosters.at(names.indexOf(choice));
    if (roster.members.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("该名单没有成员。"));
        return;
    }

    if (m_commitTimer)
        m_commitTimer->stop();
    commitFromTable();

    // 兼容以中文名或英文名定义的性别属性
    QString genderKey;
    if (const rt::RosterAttribute *a =
            rt::findAttributeByName(roster, QStringLiteral("性别")))
        genderKey = a->key;
    else if (const rt::RosterAttribute *a =
                 rt::findAttributeByName(roster, QStringLiteral("gender")))
        genderKey = a->key;

    int added = 0, updated = 0;
    for (const rt::RosterMember &rm : roster.members) {
        const QString name = rt::memberDisplayName(rm);
        if (name.isEmpty())
            continue;
        Person *target = nullptr;
        if (!rm.id.isEmpty())
            for (Person &p : m_store->people())
                if (p.id == rm.id) {
                    target = &p;
                    break;
                }
        if (!target) {
            Person p;
            p.id = rm.id.isEmpty() ? PlainSeatStore::newId(QStringLiteral("p")) : rm.id;
            p.name = name;
            m_store->people().append(p);
            target = &m_store->people().last();
            ++added;
        } else {
            ++updated;
        }
        target->name = name;
        if (!genderKey.isEmpty())
            target->gender =
                normalizeGender(rt::memberAttribute(rm, genderKey));
        const QString groupKey = normalizeGroupKey(rm.group);
        if (!groupKey.isEmpty()) {
            QString groupId;
            for (const Group &g : m_store->groups())
                if (normalizeGroupKey(g.name) == groupKey) {
                    groupId = g.id;
                    break;
                }
            if (groupId.isEmpty()) {
                Group g;
                g.id = PlainSeatStore::newId(QStringLiteral("g"));
                // 规范编号显示为「第N组」，自定义组名原样保留。
                bool numeric = false;
                const int n = groupKey.toInt(&numeric);
                g.name = (numeric && n > 0) ? QStringLiteral("第%1组").arg(n) : groupKey;
                if (!m_store->groupLayouts().isEmpty())
                    g.layoutId = m_store->groupLayouts().first().id;
                m_store->groups().append(g);
                groupId = g.id;
            }
            target->groupId = groupId;
        }
    }
    // 名单与可能新建的小组都要落盘，并让各页面同步刷新
    m_store->persistAndNotify();
    QMessageBox::information(this, QStringLiteral("导入完成"),
                             QStringLiteral("新增 %1 人，更新 %2 人。")
                                 .arg(added)
                                 .arg(updated));
}

void RosterPage::onExportToSharedRoster() {
    if (m_commitTimer)
        m_commitTimer->stop();
    commitFromTable();

    rt::Roster roster;
    QList<rt::Roster> rosters;
    rt::RosterStore::loadAll(rosters);

    // 目标名单：可选已有名单，也可直接输入新名称
    QString defaultName = rosters.isEmpty() ? QStringLiteral("统一名单")
                                            : rosters.first().name;
    QStringList names;
    for (const rt::Roster &r : rosters)
        names.append(r.name);
    if (names.isEmpty())
        names.append(defaultName);
    int defaultIndex = names.indexOf(defaultName);
    if (defaultIndex < 0) {
        names.prepend(defaultName);
        defaultIndex = 0;
    }
    bool ok = false;
    const QString target = QInputDialog::getItem(this, QStringLiteral("导出到统一名单"),
                                                 QStringLiteral("目标名单（可选已有或输入新名称）："),
                                                 names, defaultIndex, true, &ok)
                               .trimmed();
    if (!ok || target.isEmpty())
        return;
    const bool exists = rt::findRosterByName(rosters, target) != nullptr;
    if (exists)
        roster = *rt::findRosterByName(rosters, target);
    else {
        roster.id = rt::RosterStore::newRosterId(rosters);
        roster.name = target;
    }

    const QString genderKey = rt::ensureAttribute(
        roster, QStringLiteral("性别"),
        QStringList{QStringLiteral("男"), QStringLiteral("女")}).key;

    int exported = 0;
    for (const Person &p : m_store->people()) {
        const QString name = p.name.trimmed();
        if (name.isEmpty() || p.id.isEmpty())
            continue;
        rt::RosterMember &m = rt::upsertMember(roster, p.id);
        m.zhName = name; // 英文简写本插件无来源，保留统一名单里已有的值
        QString groupName;
        if (!p.groupId.isEmpty())
            for (const Group &g : m_store->groups())
                if (g.id == p.groupId) {
                    groupName = g.name;
                    break;
                }
        m.group = normalizeGroupKey(groupName);
        if (p.gender.isEmpty())
            m.attributes.remove(genderKey);
        else
            m.attributes.insert(genderKey, p.gender);
        ++exported;
    }

    if (exists) {
        if (rt::Roster *dst = rt::findRosterByName(rosters, target))
            *dst = roster;
    } else {
        rosters.append(roster);
    }

    if (!rt::RosterStore::saveAll(rosters)) {
        QMessageBox::warning(this, QStringLiteral("导出失败"),
                             QStringLiteral("无法写入统一名单文件：%1")
                                 .arg(rt::RosterStore::sharedRostersFilePath()));
        return;
    }
    QMessageBox::information(this, QStringLiteral("导出完成"),
                             QStringLiteral("已导出 %1 人到名单“%2”。")
                                 .arg(exported)
                                 .arg(target));
}
