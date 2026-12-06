/**
 * @file plainseatengine.cpp
 * @brief PlainSeat 执行引擎实现。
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
#include "plainseatengine.h"

#include <QSet>

namespace plainseat {
namespace engine {

QList<WeekBlock> weekBlocks(const QList<Step> &steps, QStringList *warnings) {
    QList<WeekBlock> blocks;
    int start = -1;
    for (int i = 0; i < steps.size(); ++i) {
        if (steps.at(i).kind != StepKind::StartWeek)
            continue;
        if (start >= 0)
            blocks.append(WeekBlock{static_cast<int>(blocks.size()), start, i - 1});
        else if (i > 0) {
            // 第一个「开启下一周」之前的步骤无法归入任何一周。
            if (warnings)
                warnings->append(
                    QStringLiteral("第一个「开启下一周」之前的 %1 个步骤不会被执行").arg(i));
        }
        start = i;
    }
    if (start >= 0)
        blocks.append(WeekBlock{static_cast<int>(blocks.size()), start,
                                static_cast<int>(steps.size()) - 1});
    if (blocks.isEmpty()) {
        if (warnings)
            warnings->append(QStringLiteral("方案中没有「开启下一周」，整段视为第 0 周"));
        if (!steps.isEmpty())
            blocks.append(WeekBlock{0, 0, static_cast<int>(steps.size()) - 1});
    }
    return blocks;
}

bool applySwitchLayout(const Step &step, const Context &ctx, RuntimeState *state,
                       QStringList *warnings, QString *error) {
    if (!state) {
        if (error)
            *error = QStringLiteral("运行态为空");
        return false;
    }
    if (!ctx.layouts) {
        if (error)
            *error = QStringLiteral("缺少布局数据");
        return false;
    }

    // 组合使用完整布局：位置布局 + 小组与位点对应 + 人员位置。
    if (ctx.fullLayouts) {
        if (const FullLayout *full = findFullLayout(*ctx.fullLayouts, step.layoutId)) {
            const ClassroomLayout *dst =
                findClassroomLayout(*ctx.layouts, full->positionLayoutId);
            if (!dst) {
                if (error)
                    *error = QStringLiteral("完整布局引用的位置布局不存在");
                return false;
            }
            RuntimeState next;
            next.layoutId = dst->id;
            QSet<QString> usedPeople;
            for (const Slot &slot : dst->positions) {
                const QString gid = full->assignment.value(slot.id);
                if (gid.isEmpty())
                    continue;
                if (ctx.groupMembers && !ctx.groupMembers->contains(gid)) {
                    if (warnings)
                        warnings->append(QStringLiteral("完整布局引用了不存在的小组，已跳过"));
                    continue;
                }
                next.assignment.insert(slot.id, gid);
                const QStringList members =
                    ctx.groupMembers ? ctx.groupMembers->value(gid) : QStringList();
                QStringList seats;
                if (step.applyMembers) {
                    for (const QString &pid : full->seats.value(slot.id)) {
                        if (pid.isEmpty() || !members.contains(pid) ||
                            usedPeople.contains(pid))
                            continue;
                        seats.append(pid);
                        usedPeople.insert(pid);
                    }
                    for (const QString &pid : members) {
                        if (usedPeople.contains(pid))
                            continue;
                        seats.append(pid);
                        usedPeople.insert(pid);
                    }
                } else {
                    // 只改组位置：组内人员按目标位点的座位顺序重新排列。
                    seats = members;
                }
                next.seats.insert(slot.id, seats);
            }
            *state = next;
            return true;
        }
    }

    if (error)
        *error = QStringLiteral("该组合引用的完整布局不存在");
    return false;
}

bool applySwapSeats(const Step &step, const Context &ctx, RuntimeState *state,
                    QStringList *warnings, QString *error) {
    if (!state) {
        if (error)
            *error = QStringLiteral("运行态为空");
        return false;
    }
    if (!ctx.layouts || !ctx.connections) {
        if (error)
            *error = QStringLiteral("缺少布局或连线数据");
        return false;
    }
    const ConnectionRecord *connection = findConnection(*ctx.connections, step.connectionId);
    if (!connection) {
        if (error)
            *error = QStringLiteral("引用的连线记录不存在");
        return false;
    }
    // 布局参数完全由连线记录携带：要求布局 = 连线起点，目标布局 = 连线终点。
    const ClassroomLayout *from = findClassroomLayout(*ctx.layouts, connection->fromLayoutId);
    const ClassroomLayout *to = findClassroomLayout(*ctx.layouts, connection->toLayoutId);
    if (!from || !to) {
        if (error)
            *error = QStringLiteral("连线引用的布局不存在");
        return false;
    }
    if (state->layoutId != connection->fromLayoutId) {
        if (error)
            *error = QStringLiteral("当前布局不是连线要求的起始布局（需要先切换到该布局）");
        return false;
    }

    const QHash<QString, QString> oldAssignment = state->assignment;
    const QHash<QString, QStringList> oldSeats = state->seats;
    QHash<QString, QString> nextAssignment;
    QHash<QString, QStringList> nextSeats;

    QSet<int> usedFrom;
    QSet<int> usedTo;
    for (const Edge &e : connection->edges) {
        if (e.from < 0 || e.from >= from->positions.size() || e.to < 0 ||
            e.to >= to->positions.size()) {
            if (warnings)
                warnings->append(QStringLiteral("跳过越界连线（%1→%2）").arg(e.from + 1).arg(e.to + 1));
            continue;
        }
        if (usedFrom.contains(e.from) || usedTo.contains(e.to)) {
            if (warnings)
                warnings->append(QStringLiteral("跳过重复连线（%1→%2）").arg(e.from + 1).arg(e.to + 1));
            continue;
        }
        usedFrom.insert(e.from);
        usedTo.insert(e.to);
        const QString fromId = from->positions.at(e.from).id;
        const QString toId = to->positions.at(e.to).id;
        const QString gid = oldAssignment.value(fromId);
        if (gid.isEmpty())
            continue;
        nextAssignment.insert(toId, gid);
        nextSeats.insert(toId, oldSeats.value(fromId));
    }

    // 未覆盖的源位点按同序号兜底搬到空目标位点，避免丢组。
    int fallback = 0;
    for (int i = 0; i < from->positions.size(); ++i) {
        if (usedFrom.contains(i))
            continue;
        const QString gid = oldAssignment.value(from->positions.at(i).id);
        if (gid.isEmpty())
            continue;
        int target = -1;
        for (int j = i; j < to->positions.size(); ++j)
            if (!usedTo.contains(j)) {
                target = j;
                break;
            }
        if (target < 0)
            for (int j = 0; j < i; ++j)
                if (!usedTo.contains(j)) {
                    target = j;
                    break;
                }
        if (target < 0) {
            if (warnings)
                warnings->append(QStringLiteral("目标布局没有空位，小组未能落座"));
            continue;
        }
        usedTo.insert(target);
        const QString toId = to->positions.at(target).id;
        nextAssignment.insert(toId, gid);
        nextSeats.insert(toId, oldSeats.value(from->positions.at(i).id));
        ++fallback;
    }
    if (fallback > 0 && warnings)
        warnings->append(QStringLiteral("有 %1 个小组未在连线中覆盖，已按序号兜底搬移").arg(fallback));

    state->layoutId = to->id;
    state->assignment = nextAssignment;
    state->seats = nextSeats;
    return true;
}

bool applyStep(const Step &step, const Context &ctx, RuntimeState *state,
               QStringList *warnings, QString *error) {
    switch (step.kind) {
    case StepKind::StartWeek:
        return true;
    case StepKind::SwitchLayout:
        return applySwitchLayout(step, ctx, state, warnings, error);
    case StepKind::SwapSeats:
        return applySwapSeats(step, ctx, state, warnings, error);
    }
    if (error)
        *error = QStringLiteral("未知步骤类型");
    return false;
}

} // namespace engine
} // namespace plainseat
