/**
 * @file plainseatstore.h
 * @brief PlainSeat 数据存取、运行态排布与函数式换座执行。
 *
 * 存储布局（直接写入插件数据目录，覆盖旧版本数据文件）：
 *   people.json              人员名单
 *   groups.json              小组
 *   group-layouts.json       小组布局模板
 *   solutions.json           全部解决方案 + 当前方案 id
 *   solution.json            当前方案（兼容旧版本读取）
 *   state.json               运行态游标与初始布局 id
 *   layouts/<id>.json        每个教室布局记录一条
 *   full-layouts/<id>.json   每份完整布局记录一条
 *   connections/<id>.json    每条连线记录一条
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
#ifndef PLAINSEATSTORE_H
#define PLAINSEATSTORE_H

#include "plainseatengine.h"
#include "plainseatmodel.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

class QJsonObject;

/// 步骤或某周不可用的原因，区分“自身出错”与“受前面错误牵连而被禁用”。
struct PlainSeatProblem {
    QString reason;          ///< 详细原因
    bool ownError = true;    ///< true=本身出错（显示 ✕）；false=前面错误未清除牵连（显示 ?）
};

class PlainSeatStore : public QObject {
    Q_OBJECT
public:
    explicit PlainSeatStore(const QString &dataDir, QObject *parent = nullptr);

    /// 读取 v2 数据并补齐默认布局/方案。返回是否成功。
    bool load();
    /// 写入全部 v2 数据文件（不广播信号）。返回是否成功。
    bool save();

    // ---- 分领域提交 ----
    void commitPeople();
    void commitGroups();
    void commitGroupLayouts();
    void commitClassroomLayouts();
    void commitFullLayouts();
    void commitLayoutGeometry();
    void commitState();
    void commitConnections();
    void commitSolution();
    void commitAll();
    void persistAndNotify();
    void notifyChanged() { emit dataChanged(); }

    // ---- 数据集合 ----
    QList<plainseat::Person> &people() { return m_people; }
    QList<plainseat::Group> &groups() { return m_groups; }
    QList<plainseat::GroupLayout> &groupLayouts() { return m_groupLayouts; }
    QList<plainseat::ClassroomLayout> &classroomLayouts() { return m_layouts; }
    QList<plainseat::FullLayout> &fullLayouts() { return m_fullLayouts; }
    QList<plainseat::ConnectionRecord> &connections() { return m_connections; }
    plainseat::Solution &solution() { return m_solution; }

    const QList<plainseat::Person> &people() const { return m_people; }
    const QList<plainseat::Group> &groups() const { return m_groups; }
    const QList<plainseat::GroupLayout> &groupLayouts() const { return m_groupLayouts; }
    const QList<plainseat::ClassroomLayout> &classroomLayouts() const { return m_layouts; }
    const QList<plainseat::FullLayout> &fullLayouts() const { return m_fullLayouts; }
    const QList<plainseat::ConnectionRecord> &connections() const { return m_connections; }
    const plainseat::Solution &solution() const { return m_solution; }

    plainseat::Person *person(const QString &id);
    plainseat::Group *group(const QString &id);
    plainseat::GroupLayout *groupLayout(const QString &id);
    plainseat::ClassroomLayout *classroomLayout(const QString &id);
    plainseat::FullLayout *fullLayout(const QString &id);
    plainseat::ConnectionRecord *connection(const QString &id);
    plainseat::Step *stepAt(int index);

    // ---- 活动布局 / 运行态 ----
    QString activeClassroomLayoutId() const { return m_state.layoutId; }
    void setActiveClassroomLayoutId(const QString &id);
    plainseat::ClassroomLayout *activeClassroomLayout();
    const plainseat::ClassroomLayout *activeClassroomLayout() const;

    QStringList membersOf(const QString &groupId) const;
    void assignPersonToGroup(const QString &personId, const QString &groupId);

    // ---- 运行态排布 ----
    QHash<QString, QString> assignment() const { return m_state.assignment; }
    void resetAssignment();
    void reconcileAssignment();
    void reconcileAssignmentAndNotify();

    // ---- 桌位级落座 ----
    QStringList seatsForSlot(const QString &slotId) const;
    bool swapGroupSlots(int fromSlot, int toSlot);
    bool movePersonToSeat(const QString &personId, int fromSlot, int fromDesk,
                          int toSlot, int toDesk);

    // ---- 记录 CRUD ----
    plainseat::ClassroomLayout *createClassroomLayout(const QString &name,
                                                      QString *error = nullptr);
    bool renameClassroomLayout(const QString &id, const QString &name,
                               QString *error = nullptr);
    bool removeClassroomLayout(const QString &id, QString *error = nullptr);
    /// 完整布局：引用位置布局，并保存小组与位点对应关系、人员位置。
    plainseat::FullLayout *createFullLayout(const QString &name,
                                            const QString &positionLayoutId = QString(),
                                            QString *error = nullptr);
    bool renameFullLayout(const QString &id, const QString &name,
                          QString *error = nullptr);
    bool removeFullLayout(const QString &id, QString *error = nullptr);
    /// 更换完整布局引用的位置布局，按位点序号重映射组与人员。
    bool setFullLayoutPositionLayout(const QString &id, const QString &positionLayoutId,
                                     QString *error = nullptr);
    /// 完整布局内的排布编辑（画布拖动使用）。
    bool swapGroupSlotsInFullLayout(const QString &fullLayoutId, int fromSlot, int toSlot);
    bool movePersonInFullLayout(const QString &fullLayoutId, const QString &personId,
                                int fromSlot, int fromDesk, int toSlot, int toDesk);
    plainseat::ConnectionRecord *createConnection(const QString &name,
                                                  QString *error = nullptr);
    bool renameConnection(const QString &id, const QString &name, QString *error = nullptr);
    bool removeConnection(const QString &id, QString *error = nullptr);
    bool setConnectionEndpoints(const QString &id, const QString &fromLayoutId,
                                const QString &toLayoutId, QString *error = nullptr);
    bool setConnectionEdge(const QString &connectionId, int from, int to,
                           QString *error = nullptr);
    bool removeConnectionEdge(const QString &connectionId, int edgeIndex);
    /// 引用计数（删除前提示用）。
    int layoutReferenceCount(const QString &layoutId) const;

    // ---- 执行顺序（步骤）----
    int insertStep(plainseat::StepKind kind, int index = -1, QString *error = nullptr);
    /// 复制一条步骤（生成新 id），插入到源步骤之后。返回新步骤索引。
    int duplicateStep(int index, QString *error = nullptr);
    bool removeStep(int index, QString *error = nullptr);
    bool moveStep(int from, int to);
    QList<plainseat::WeekBlock> weekBlocks() const;
    /// 模拟执行，返回不可用步骤的索引及原因（区分自身出错 / 受前面错误牵连）。
    QHash<int, PlainSeatProblem> stepFailures();
    /// 每周是否可用：只看周末状态——仍有未被组合法清除的错误（含此前延续）才不可用。
    QHash<int, PlainSeatProblem> weekProblems();

    // ---- 解决方案 ----
    /// 全部解决方案（含当前方案的最新内容）。
    QList<plainseat::Solution> solutions() const;
    QString activeSolutionId() const { return m_solution.id; }
    /// 新建一个空解决方案并切换过去。
    bool createSolution(QString *error = nullptr);
    /// 切换当前解决方案（会重置运行态）。
    bool setActiveSolution(const QString &id, QString *error = nullptr);
    /// 某完整布局被哪些解决方案/步骤引用，形如「「执行顺序」第 3、5 步」。
    QStringList fullLayoutReferences(const QString &id) const;
    /// 该完整布局是否被当前方案之外的解决方案引用。
    bool fullLayoutReferencedByOtherSolutions(const QString &id) const;
    /// 某连线被哪些解决方案/步骤引用，形如「「执行顺序」第 3、5 步」。
    QStringList connectionReferences(const QString &id) const;
    /// 该连线是否被当前方案之外的解决方案引用。
    bool connectionReferencedByOtherSolutions(const QString &id) const;

    // ---- 临时层 ----
    /// 指定周内临时组合步骤的索引；不存在返回 -1。
    int temporaryStepIndex(int week) const;
    /// 供主界面拖动使用：若该周已有临时层则返回其布局 id，否则基于当前排布新建并返回。
    QString ensureTemporaryForDrag(int week, QString *error = nullptr);
    /// 把该周的临时步骤移动到该周末尾。
    void moveTemporaryStepToWeekEnd(int week);
    /// 把临时层的位点布局切换到 layoutId（小组按现有顺序重排到新布局的位点）。
    bool applyLayoutToTemporaryLayer(const QString &layoutId, int week,
                                     QString *error = nullptr);
    /// 把临时组合转为普通组合（保留步骤与该完整布局），长期生效。
    bool persistTemporaryStep(int index, QString *error = nullptr);

    // ---- 周执行 ----
    int currentWeek() const { return m_currentWeek; }
    bool executeNextWeek(QString *error = nullptr);
    bool executePrevWeek(QString *error = nullptr);
    /// 直接切换到指定周（-1 = 未开始），按当前方案重算该周结束时的真实排布。
    bool goToWeek(int week, QString *error = nullptr);
    void resetRuntime();
    plainseat::StepPreview previewAtStep(int index) const;

    // ---- 结构编辑 ----
    bool removeSlotAt(const QString &layoutId, int slotIndex);

    // ---- 工具 ----
    static QString newId(const QString &prefix);
    QString dataDir() const;
    QStringList dataFiles() const;

signals:
    void dataChanged();
    void assignmentChanged();
    void layoutChanged();
    void solutionChanged();
    void runtimeChanged();

private:
    QString rootPath(const QString &file = QString()) const;
    QString layoutsDir() const;
    QString fullLayoutsDir() const;
    QString connectionsDir() const;
    void seedIfEmpty();
    void sanitizeSeats();
    void ensureRuntimeValid();
    /// 校正临时层不变式：每个临时层始终位于其所在周末尾，并按周次自动改名。
    void normalizeTemporarySteps();
    /// 清除不再被任何步骤引用的临时层完整布局。返回是否发生了删除。
    bool pruneUnreferencedTemporaryLayouts();
    /// 方案/布局等数据变更后，按当前方案重算当前周运行态，避免显示与执行不一致。
    void revalidateRuntime();
    /// 把当前周的临时层叠加到运行态上（仅用于显示，不参与布局计算）。
    void applyTemporaryOverlay();
    QStringList normalizedGroupSeats(const QString &groupId, const QStringList &stored) const;
    plainseat::RuntimeState initialState() const;
    /// 从初始排布起，顺序执行到 lastIndex（含）后的状态；不依赖任何运行快照，保证预览/执行一致。
    /// 出错步骤不中断推算；pendingError 非空表示到该步为止仍有未被组合法清除的错误。
    plainseat::RuntimeState stateUpToStep(int lastIndex, plainseat::engine::Context *ctx,
                                         QStringList *warnings,
                                         QString *pendingError = nullptr) const;
    QString newStepId(plainseat::StepKind kind);
    void buildContext(plainseat::engine::Context *ctx);
    void emitAllSignals();
    bool executeWeek(int targetWeek, QString *error, QStringList *warnings);
    void writeLayoutFiles() const;
    void writeFullLayoutFiles() const;
    void writeConnectionFiles() const;
    /// 把当前方案内容回写到方案列表（不存在则追加）。
    void syncActiveSolution();

    QString m_dataDir;
    QList<plainseat::Person> m_people;
    QList<plainseat::Group> m_groups;
    QList<plainseat::GroupLayout> m_groupLayouts;
    QList<plainseat::ClassroomLayout> m_layouts;
    QList<plainseat::FullLayout> m_fullLayouts;
    QList<plainseat::ConnectionRecord> m_connections;
    plainseat::Solution m_solution;
    QList<plainseat::Solution> m_solutions; ///< 全部解决方案（含当前方案）

    plainseat::RuntimeState m_state;
    /// 初始排布所用的位置布局 id（初始排布由小组顺序纯派生，不再持久化人员快照）。
    QString m_initialLayoutId;
    /// 位置布局的显示顺序（拖动排序后持久化）。
    QStringList m_layoutOrder;
    QHash<QString, QStringList> m_groupMembersCache;
    int m_currentWeek = -1;
    QString m_cursorStepId;
    bool m_loading = false;
};

#endif // PLAINSEATSTORE_H
