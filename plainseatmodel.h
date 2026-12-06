/**
 * @file plainseatmodel.h
 * @brief PlainSeat 的纯数据结构（与界面、持久化解耦）。
 *
 * 设计要点：
 *  - 桌子等大（统一 deskSize），Desk 只记录组内网格坐标 (gx,gy) 与朝向 rot。
 *  - Slot 只记录「小组中心位置」(x,y) 与朝向。
 *  - 布局（ClassroomLayout）与连线（ConnectionRecord）各自是独立记录，
 *    各有可编辑显示名，按 id 被「方案」中的步骤引用。
 *  - 方案（Solution）由若干函数步骤组成并按顺序执行：
 *      · StartWeek   开启下一周（一周 = 两个标记之间的步骤块）
 *      · SwitchLayout 切换到目标布局（可指定是否连组内人员一起搬）
 *      · SwapSeats    在当前布局为 from 时，按连线把组搬到目标布局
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
#ifndef PLAINSEATMODEL_H
#define PLAINSEATMODEL_H

#include <QHash>
#include <QList>
#include <QPointF>
#include <QString>
#include <QStringList>

namespace plainseat {

/// 人员。
struct Person {
    QString id;
    QString name;
    QString gender;   ///< "M"/"F"/空
    QString groupId;  ///< 所属小组（空 = 未分组）
};

/// 小组：采用的小组布局模板。成员归属由 Person.groupId 唯一决定。
struct Group {
    QString id;
    QString name;
    QString color = QStringLiteral("#0078D4");
    QString layoutId; ///< 引用 GroupLayout.id
};

/// 一张桌子在「小组布局」里的摆放（组内网格坐标 + 朝向）。
struct Desk {
    int gx = 0;
    int gy = 0;
    int rot = 0; ///< 0 = 水平，90 = 垂直
};

/// 小组布局模板：一组等大桌子的自由组合。
struct GroupLayout {
    QString id;
    QString name;
    QList<Desk> desks;
};

/// 组位置：教室里的一个中心坐标（不与特定小组绑定）。
struct Slot {
    QString id;
    double x = 0;
    double y = 0;
    int rot = 0; ///< 放在该位置的小组整体朝向
};

/// 教室布局记录（位置布局）：只描述位点，一条记录一个 JSON 文件。
struct ClassroomLayout {
    QString id;
    QString name;
    double width = 1200;
    double height = 800;
    int deskSize = 56;
    QList<Slot> positions;
};

/// 完整布局：引用一个位置布局，并记录小组与位点的对应关系、每个位点的人员位置。
/// 连线的起止布局使用「位置布局」，组合步骤使用「完整布局」。
struct FullLayout {
    QString id;              ///< fl-xxxx
    QString name;
    QString positionLayoutId;                 ///< 引用的位置布局（ClassroomLayout.id）
    QHash<QString, QString> assignment;       ///< slotId -> groupId
    QHash<QString, QStringList> seats;        ///< slotId -> 各桌位人员
};

/// 连线边：from/to 都是各自布局内的位点序号（0-based）。
struct Edge {
    int from = -1;
    int to = -1;
};

/// 连线记录（原「换座方法」）：一条记录一个 JSON 文件，有可编辑显示名。
struct ConnectionRecord {
    QString id;        ///< con-xxxx
    QString name;      ///< 可编辑显示名
    QString fromLayoutId;
    QString toLayoutId;
    QList<Edge> edges;
};

/// 函数步骤类型。
enum class StepKind {
    StartWeek,    ///< 开启下一周
    SwitchLayout, ///< 切换到布局
    SwapSeats     ///< 执行换座
};

/// 方案中的一条函数步骤。函数不单独存文件，只存引用 id。
struct Step {
    QString id;     ///< stp-xxxx
    StepKind kind = StepKind::SwitchLayout;
    QString layoutId;       ///< a：引用的完整布局 id（换座的布局参数由连线记录携带）
    QString connectionId;   ///< b 引用的连线记录（其端点决定要求/目标布局）
    bool applyMembers = true; ///< a：true = 应用完整布局中的人员位置；false = 只改组位置
    bool temporary = false;   ///< 临时层：位于当前周末尾的组合，可持久化为普通组合
};

/// 方案：由多个函数步骤组成，函数列表与执行顺序存在方案文件里。
struct Solution {
    QString id = QStringLiteral("sol-main");
    QString name = QStringLiteral("执行顺序");
    bool loop = false; ///< 最后一周之后是否回到第 0 周
    QList<Step> steps;
};

/// 一周 = 从一个 StartWeek 到下一个 StartWeek 之前的步骤块（闭区间）。
struct WeekBlock {
    int week = 0;
    int startStep = 0;
    int endStep = 0;
};

/// 运行态排布（执行引擎的输入/输出）。
struct RuntimeState {
    QString layoutId;
    QHash<QString, QString> assignment; ///< slotId -> groupId
    QHash<QString, QStringList> seats;  ///< slotId -> 各桌位成员
};

/// 选中执行项时给画布的只读预览。
struct StepPreview {
    QString layoutId;
    QHash<QString, QString> assignment;
    QHash<QString, QStringList> seats;
    QString connectionId;
    QStringList warnings;
};

/// 便捷查找。
inline const Group *findGroup(const QList<Group> &groups, const QString &id) {
    for (const Group &g : groups)
        if (g.id == id)
            return &g;
    return nullptr;
}

inline const GroupLayout *findGroupLayout(const QList<GroupLayout> &layouts,
                                          const QString &id) {
    for (const GroupLayout &l : layouts)
        if (l.id == id)
            return &l;
    return nullptr;
}

inline const ClassroomLayout *findClassroomLayout(const QList<ClassroomLayout> &layouts,
                                                  const QString &id) {
    for (const ClassroomLayout &l : layouts)
        if (l.id == id)
            return &l;
    return nullptr;
}

inline const ConnectionRecord *findConnection(const QList<ConnectionRecord> &connections,
                                              const QString &id) {
    for (const ConnectionRecord &c : connections)
        if (c.id == id)
            return &c;
    return nullptr;
}

inline const FullLayout *findFullLayout(const QList<FullLayout> &layouts, const QString &id) {
    for (const FullLayout &l : layouts)
        if (l.id == id)
            return &l;
    return nullptr;
}

inline QString stepKindName(StepKind kind) {
    switch (kind) {
    case StepKind::StartWeek:
        return QStringLiteral("开启下一周");
    case StepKind::SwitchLayout:
        return QStringLiteral("组合");
    case StepKind::SwapSeats:
        return QStringLiteral("连线换座");
    }
    return QString();
}

} // namespace plainseat

#endif // PLAINSEATMODEL_H
