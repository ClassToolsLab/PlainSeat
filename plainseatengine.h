/**
 * @file plainseatengine.h
 * @brief PlainSeat 执行引擎：周次分块、切换布局、执行换座（纯逻辑）。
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
#ifndef PLAINSEATENGINE_H
#define PLAINSEATENGINE_H

#include "plainseatmodel.h"

namespace plainseat {
namespace engine {

/// 执行上下文：步骤只存引用 id，执行时由 Store 提供被引用记录与成员顺序。
struct Context {
    const QList<ClassroomLayout> *layouts = nullptr;      ///< 位置布局
    const QList<FullLayout> *fullLayouts = nullptr;       ///< 完整布局
    const QList<ConnectionRecord> *connections = nullptr;
    const QHash<QString, QStringList> *groupMembers = nullptr;
};

/// 按 StartWeek 把步骤切成若干周；没有标记时整段视为第 0 周并给出 warning。
QList<WeekBlock> weekBlocks(const QList<Step> &steps, QStringList *warnings = nullptr);

/// a. 切换到完整布局：套用其位置布局、小组与位点对应关系以及人员位置。
bool applySwitchLayout(const Step &step, const Context &ctx, RuntimeState *state,
                       QStringList *warnings, QString *error);

/// b. 执行换座：要求当前布局为连线记录的起始布局，按连线把组搬到目标布局。
bool applySwapSeats(const Step &step, const Context &ctx, RuntimeState *state,
                    QStringList *warnings, QString *error);

/// 执行任意步骤；StartWeek 不改变运行态。
bool applyStep(const Step &step, const Context &ctx, RuntimeState *state,
               QStringList *warnings, QString *error);

} // namespace engine
} // namespace plainseat

#endif // PLAINSEATENGINE_H
