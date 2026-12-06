/**
 * @file layoutrosterpresenter.h
 * @brief 「布局与名单」合并页的 MVP 呈现器。
 *
 * 视图只负责渲染与收集输入；小组、成员归属、小组布局模板的全部读写都经过本类，
 * 由它调用 PlainSeatStore（Model）并广播统一的变更信号。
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
#ifndef LAYOUTROSTERPRESENTER_H
#define LAYOUTROSTERPRESENTER_H

#include <QObject>
#include <QStringList>

class PlainSeatStore;

class LayoutRosterPresenter : public QObject {
    Q_OBJECT
public:
    explicit LayoutRosterPresenter(PlainSeatStore *store, QObject *parent = nullptr);

    PlainSeatStore *store() const { return m_store; }

    // ---- 只读查询（供视图渲染）----
    QStringList groupIds() const;
    QStringList groupNames() const;
    QString groupColor(const QString &groupId) const;
    QString groupLayoutId(const QString &groupId) const;
    QStringList memberIds(const QString &groupId) const;
    QStringList unassignedIds() const;
    QStringList personName(const QString &personId) const;

    QStringList groupLayoutIds() const;
    QStringList groupLayoutNames() const;

    // ---- 小组与成员 ----
    void addGroup();
    void removeGroup(const QString &groupId);
    void renameGroup(const QString &groupId, const QString &name);
    void setGroupColor(const QString &groupId, const QString &color);
    void setGroupLayout(const QString &groupId, const QString &layoutId);
    void assignMembers(const QStringList &personIds, const QString &groupId);
    void unassignMembers(const QStringList &personIds);
    void autoSplitMembers();
    /// 批量录入：每行「姓名[,性别]」，返回新增人数。
    int parseRoster(const QString &text);

    // ---- 小组布局模板 ----
    void addGroupLayout(const QString &name, int rows, int cols, bool vertical);
    void removeGroupLayout(const QString &layoutId);
    void renameGroupLayout(const QString &layoutId, const QString &name);
    void rotateDesk(const QString &layoutId, int deskIndex);
    /// 画布直接改了几何后，落盘并广播（adopt 到 Model）。
    void commitGroupLayoutGeometry();

signals:
    void groupsChanged();
    void membersChanged();
    void groupLayoutsChanged();

private:
    void emitAll();

    PlainSeatStore *m_store = nullptr;
};

#endif // LAYOUTROSTERPRESENTER_H
