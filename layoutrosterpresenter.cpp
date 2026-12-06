/**
 * @file layoutrosterpresenter.cpp
 * @brief 「布局与名单」呈现器实现。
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
#include "layoutrosterpresenter.h"

#include "plainseatstore.h"

#include <QRegularExpression>
#include <QSet>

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
} // namespace

LayoutRosterPresenter::LayoutRosterPresenter(PlainSeatStore *store, QObject *parent)
    : QObject(parent), m_store(store) {
    if (m_store) {
        connect(m_store, &PlainSeatStore::dataChanged, this,
                &LayoutRosterPresenter::emitAll);
        connect(m_store, &PlainSeatStore::layoutChanged, this,
                &LayoutRosterPresenter::groupLayoutsChanged);
    }
}

void LayoutRosterPresenter::emitAll() {
    emit groupsChanged();
    emit membersChanged();
    emit groupLayoutsChanged();
}

QStringList LayoutRosterPresenter::groupIds() const {
    QStringList ids;
    if (m_store)
        for (const Group &g : m_store->groups())
            ids << g.id;
    return ids;
}

QStringList LayoutRosterPresenter::groupNames() const {
    QStringList names;
    if (m_store)
        for (const Group &g : m_store->groups())
            names << g.name;
    return names;
}

QString LayoutRosterPresenter::groupColor(const QString &groupId) const {
    if (const Group *g = m_store ? m_store->group(groupId) : nullptr)
        return g->color;
    return QStringLiteral("#0078D4");
}

QString LayoutRosterPresenter::groupLayoutId(const QString &groupId) const {
    if (const Group *g = m_store ? m_store->group(groupId) : nullptr)
        return g->layoutId;
    return QString();
}

QStringList LayoutRosterPresenter::memberIds(const QString &groupId) const {
    QStringList ids;
    if (m_store)
        for (const Person &p : m_store->people())
            if (p.groupId == groupId)
                ids << p.id;
    return ids;
}

QStringList LayoutRosterPresenter::unassignedIds() const {
    QStringList ids;
    if (m_store)
        for (const Person &p : m_store->people())
            if (p.groupId.isEmpty() || !m_store->group(p.groupId))
                ids << p.id;
    return ids;
}

QStringList LayoutRosterPresenter::personName(const QString &personId) const {
    if (const Person *p = m_store ? m_store->person(personId) : nullptr)
        return {p->name};
    return {personId};
}

QStringList LayoutRosterPresenter::groupLayoutIds() const {
    QStringList ids;
    if (m_store)
        for (const GroupLayout &l : m_store->groupLayouts())
            ids << l.id;
    return ids;
}

QStringList LayoutRosterPresenter::groupLayoutNames() const {
    QStringList names;
    if (m_store)
        for (const GroupLayout &l : m_store->groupLayouts())
            names << l.name;
    return names;
}

void LayoutRosterPresenter::addGroup() {
    if (!m_store)
        return;
    Group g;
    g.id = PlainSeatStore::newId(QStringLiteral("g"));
    g.name = QStringLiteral("第%1组").arg(m_store->groups().size() + 1);
    if (!m_store->groupLayouts().isEmpty())
        g.layoutId = m_store->groupLayouts().first().id;
    m_store->groups().append(g);
    m_store->persistAndNotify();
}

void LayoutRosterPresenter::removeGroup(const QString &groupId) {
    if (!m_store || groupId.isEmpty())
        return;
    for (int i = 0; i < m_store->groups().size(); ++i) {
        if (m_store->groups().at(i).id == groupId) {
            m_store->groups().removeAt(i);
            break;
        }
    }
    for (Person &p : m_store->people())
        if (p.groupId == groupId)
            p.groupId.clear();
    m_store->reconcileAssignmentAndNotify();
}

void LayoutRosterPresenter::renameGroup(const QString &groupId, const QString &name) {
    Group *g = m_store ? m_store->group(groupId) : nullptr;
    const QString trimmed = name.trimmed();
    if (!g || trimmed.isEmpty() || trimmed == g->name)
        return;
    g->name = trimmed;
    m_store->persistAndNotify();
}

void LayoutRosterPresenter::setGroupColor(const QString &groupId, const QString &color) {
    Group *g = m_store ? m_store->group(groupId) : nullptr;
    if (!g || color.isEmpty())
        return;
    g->color = color;
    m_store->persistAndNotify();
}

void LayoutRosterPresenter::setGroupLayout(const QString &groupId, const QString &layoutId) {
    Group *g = m_store ? m_store->group(groupId) : nullptr;
    if (!g || layoutId.isEmpty() || g->layoutId == layoutId)
        return;
    g->layoutId = layoutId;
    m_store->persistAndNotify();
}

void LayoutRosterPresenter::assignMembers(const QStringList &personIds,
                                          const QString &groupId) {
    if (!m_store || groupId.isEmpty())
        return;
    for (Person &p : m_store->people())
        if (personIds.contains(p.id))
            p.groupId = groupId;
    m_store->persistAndNotify();
}

void LayoutRosterPresenter::unassignMembers(const QStringList &personIds) {
    if (!m_store)
        return;
    for (Person &p : m_store->people())
        if (personIds.contains(p.id))
            p.groupId.clear();
    m_store->persistAndNotify();
}

void LayoutRosterPresenter::autoSplitMembers() {
    if (!m_store || m_store->groups().isEmpty() || m_store->people().isEmpty())
        return;
    const int n = m_store->groups().size();
    int k = 0;
    for (Person &p : m_store->people())
        p.groupId = m_store->groups().at(k++ % n).id;
    m_store->persistAndNotify();
}

int LayoutRosterPresenter::parseRoster(const QString &text) {
    if (!m_store)
        return 0;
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
        if (p.name.isEmpty())
            continue;
        if (parts.size() > 1)
            p.gender = normalizeGender(parts.at(1));
        m_store->people().append(p);
        ++added;
    }
    if (added > 0)
        m_store->persistAndNotify();
    return added;
}

void LayoutRosterPresenter::addGroupLayout(const QString &name, int rows, int cols,
                                           bool vertical) {
    if (!m_store)
        return;
    GroupLayout l;
    l.id = PlainSeatStore::newId(QStringLiteral("gl"));
    l.name = name.trimmed().isEmpty()
                 ? QStringLiteral("布局%1").arg(m_store->groupLayouts().size() + 1)
                 : name.trimmed();
    const int r = qMax(1, rows);
    const int c = qMax(1, cols);
    for (int y = 0; y < r; ++y)
        for (int x = 0; x < c; ++x)
            l.desks.append({x, y, vertical ? 90 : 0});
    m_store->groupLayouts().append(l);
    m_store->persistAndNotify();
}

void LayoutRosterPresenter::removeGroupLayout(const QString &layoutId) {
    if (!m_store || m_store->groupLayouts().size() <= 1 || layoutId.isEmpty())
        return;
    for (int i = 0; i < m_store->groupLayouts().size(); ++i) {
        if (m_store->groupLayouts().at(i).id == layoutId) {
            m_store->groupLayouts().removeAt(i);
            break;
        }
    }
    const QString fallback = m_store->groupLayouts().first().id;
    for (Group &g : m_store->groups())
        if (g.layoutId == layoutId)
            g.layoutId = fallback;
    m_store->persistAndNotify();
}

void LayoutRosterPresenter::renameGroupLayout(const QString &layoutId,
                                              const QString &name) {
    GroupLayout *l = m_store ? m_store->groupLayout(layoutId) : nullptr;
    const QString trimmed = name.trimmed();
    if (!l || trimmed.isEmpty() || trimmed == l->name)
        return;
    l->name = trimmed;
    m_store->persistAndNotify();
}

void LayoutRosterPresenter::rotateDesk(const QString &layoutId, int deskIndex) {
    GroupLayout *l = m_store ? m_store->groupLayout(layoutId) : nullptr;
    if (!l || deskIndex < 0 || deskIndex >= l->desks.size())
        return;
    l->desks[deskIndex].rot = (l->desks[deskIndex].rot == 90) ? 0 : 90;
    m_store->commitGroupLayouts();
}

void LayoutRosterPresenter::commitGroupLayoutGeometry() {
    if (m_store)
        m_store->commitGroupLayouts();
}
