/**
 * @file plainseatstore.cpp
 * @brief PlainSeat 数据存取实现（v2 存储 + 运行态 + 周执行）。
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
#include "plainseatstore.h"

#include "plainseatengine.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QUuid>

using namespace plainseat;

namespace {

constexpr int kVersion = 1;

QString kindToString(StepKind kind) {
    switch (kind) {
    case StepKind::StartWeek:
        return QStringLiteral("week");
    case StepKind::SwitchLayout:
        return QStringLiteral("layout");
    case StepKind::SwapSeats:
        return QStringLiteral("swap");
    }
    return QStringLiteral("layout");
}

StepKind kindFromString(const QString &value) {
    if (value == QLatin1String("week"))
        return StepKind::StartWeek;
    if (value == QLatin1String("swap"))
        return StepKind::SwapSeats;
    return StepKind::SwitchLayout;
}

bool readJsonObject(const QString &path, QJsonObject *out) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject())
        return false;
    *out = doc.object();
    return true;
}

bool writeJsonObject(const QString &path, const QJsonObject &obj) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    return file.commit();
}

QJsonObject assignmentToJson(const QHash<QString, QString> &assignment) {
    QJsonObject obj;
    for (auto it = assignment.constBegin(); it != assignment.constEnd(); ++it)
        obj.insert(it.key(), it.value());
    return obj;
}

QHash<QString, QString> assignmentFromJson(const QJsonObject &obj) {
    QHash<QString, QString> assignment;
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it)
        assignment.insert(it.key(), it.value().toString());
    return assignment;
}

QJsonObject seatsToJson(const QHash<QString, QStringList> &seats) {
    QJsonObject obj;
    for (auto it = seats.constBegin(); it != seats.constEnd(); ++it) {
        QJsonArray arr;
        for (const QString &id : it.value())
            arr.append(id);
        obj.insert(it.key(), arr);
    }
    return obj;
}

QHash<QString, QStringList> seatsFromJson(const QJsonObject &obj) {
    QHash<QString, QStringList> seats;
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
        QStringList list;
        for (const QJsonValue &v : it.value().toArray())
            list.append(v.toString());
        seats.insert(it.key(), list);
    }
    return seats;
}

QJsonObject personToJson(const Person &p) {
    QJsonObject o;
    o["id"] = p.id;
    o["name"] = p.name;
    o["gender"] = p.gender;
    o["groupId"] = p.groupId;
    return o;
}

Person personFromJson(const QJsonObject &o) {
    Person p;
    p.id = o.value("id").toString();
    p.name = o.value("name").toString();
    p.gender = o.value("gender").toString();
    p.groupId = o.value("groupId").toString();
    return p;
}

QJsonObject groupToJson(const Group &g) {
    QJsonObject o;
    o["id"] = g.id;
    o["name"] = g.name;
    o["color"] = g.color;
    o["layoutId"] = g.layoutId;
    return o;
}

Group groupFromJson(const QJsonObject &o) {
    Group g;
    g.id = o.value("id").toString();
    g.name = o.value("name").toString();
    g.color = o.value("color").toString(QStringLiteral("#0078D4"));
    g.layoutId = o.value("layoutId").toString();
    return g;
}

QJsonObject deskToJson(const Desk &d) {
    QJsonObject o;
    o["gx"] = d.gx;
    o["gy"] = d.gy;
    o["rot"] = d.rot;
    return o;
}

Desk deskFromJson(const QJsonObject &o) {
    Desk d;
    d.gx = o.value("gx").toInt();
    d.gy = o.value("gy").toInt();
    d.rot = o.value("rot").toInt();
    return d;
}

QJsonObject groupLayoutToJson(const GroupLayout &l) {
    QJsonObject o;
    o["id"] = l.id;
    o["name"] = l.name;
    QJsonArray desks;
    for (const Desk &d : l.desks)
        desks.append(deskToJson(d));
    o["desks"] = desks;
    return o;
}

GroupLayout groupLayoutFromJson(const QJsonObject &o) {
    GroupLayout l;
    l.id = o.value("id").toString();
    l.name = o.value("name").toString();
    for (const QJsonValue &v : o.value("desks").toArray())
        l.desks.append(deskFromJson(v.toObject()));
    return l;
}

QJsonObject slotToJson(const Slot &s) {
    QJsonObject o;
    o["id"] = s.id;
    o["x"] = s.x;
    o["y"] = s.y;
    o["rot"] = s.rot;
    return o;
}

Slot slotFromJson(const QJsonObject &o) {
    Slot s;
    s.id = o.value("id").toString();
    s.x = o.value("x").toDouble();
    s.y = o.value("y").toDouble();
    s.rot = o.value("rot").toInt();
    return s;
}

QJsonObject layoutToJson(const ClassroomLayout &c) {
    QJsonObject o;
    o["version"] = kVersion;
    o["id"] = c.id;
    o["name"] = c.name;
    o["width"] = c.width;
    o["height"] = c.height;
    o["deskSize"] = c.deskSize;
    QJsonArray slotArray;
    for (const Slot &s : c.positions)
        slotArray.append(slotToJson(s));
    o["slots"] = slotArray;
    return o;
}

ClassroomLayout layoutFromJson(const QJsonObject &o) {
    ClassroomLayout c;
    c.id = o.value("id").toString();
    c.name = o.value("name").toString();
    c.width = o.value("width").toDouble(1200);
    c.height = o.value("height").toDouble(800);
    c.deskSize = o.value("deskSize").toInt(56);
    for (const QJsonValue &v : o.value("slots").toArray())
        c.positions.append(slotFromJson(v.toObject()));
    return c;
}

QJsonObject connectionToJson(const ConnectionRecord &c) {
    QJsonObject o;
    o["version"] = kVersion;
    o["id"] = c.id;
    o["name"] = c.name;
    o["from"] = c.fromLayoutId;
    o["to"] = c.toLayoutId;
    QJsonArray edges;
    for (const Edge &e : c.edges) {
        QJsonObject eo;
        eo["from"] = e.from;
        eo["to"] = e.to;
        edges.append(eo);
    }
    o["edges"] = edges;
    return o;
}

ConnectionRecord connectionFromJson(const QJsonObject &o) {
    ConnectionRecord c;
    c.id = o.value("id").toString();
    c.name = o.value("name").toString();
    c.fromLayoutId = o.value("from").toString();
    c.toLayoutId = o.value("to").toString();
    for (const QJsonValue &v : o.value("edges").toArray()) {
        const QJsonObject eo = v.toObject();
        Edge e;
        e.from = eo.value("from").toInt(-1);
        e.to = eo.value("to").toInt(-1);
        if (e.from >= 0 && e.to >= 0)
            c.edges.append(e);
    }
    return c;
}

QJsonObject fullLayoutToJson(const FullLayout &f) {
    QJsonObject o;
    o["version"] = kVersion;
    o["id"] = f.id;
    o["name"] = f.name;
    o["positionLayoutId"] = f.positionLayoutId;
    o["assignment"] = assignmentToJson(f.assignment);
    o["seats"] = seatsToJson(f.seats);
    return o;
}

FullLayout fullLayoutFromJson(const QJsonObject &o) {
    FullLayout f;
    f.id = o.value("id").toString();
    f.name = o.value("name").toString();
    f.positionLayoutId = o.value("positionLayoutId").toString();
    f.assignment = assignmentFromJson(o.value("assignment").toObject());
    f.seats = seatsFromJson(o.value("seats").toObject());
    return f;
}

QJsonObject stepToJson(const Step &s) {
    QJsonObject o;
    o["id"] = s.id;
    o["kind"] = kindToString(s.kind);
    o["layoutId"] = s.layoutId;
    o["connectionId"] = s.connectionId;
    o["applyMembers"] = s.applyMembers;
    o["temporary"] = s.temporary;
    return o;
}

Step stepFromJson(const QJsonObject &o) {
    Step s;
    s.id = o.value("id").toString();
    s.kind = kindFromString(o.value("kind").toString());
    s.layoutId = o.value("layoutId").toString();
    s.connectionId = o.value("connectionId").toString();
    s.applyMembers = o.value("applyMembers").toBool(true);
    s.temporary = o.value("temporary").toBool(false);
    return s;
}

QJsonObject solutionToJson(const Solution &s) {
    QJsonObject o;
    o["version"] = kVersion;
    o["id"] = s.id;
    o["name"] = s.name;
    o["loop"] = s.loop;
    QJsonArray steps;
    for (const Step &step : s.steps)
        steps.append(stepToJson(step));
    o["steps"] = steps;
    return o;
}

Solution solutionFromJson(const QJsonObject &o) {
    Solution s;
    s.id = o.value("id").toString(QStringLiteral("sol-main"));
    s.name = o.value("name").toString(QStringLiteral("执行顺序"));
    s.loop = o.value("loop").toBool(false);
    for (const QJsonValue &v : o.value("steps").toArray())
        s.steps.append(stepFromJson(v.toObject()));
    return s;
}

QJsonObject runtimeToJson(const RuntimeState &state) {
    QJsonObject o;
    o["layoutId"] = state.layoutId;
    o["assignment"] = assignmentToJson(state.assignment);
    o["seats"] = seatsToJson(state.seats);
    return o;
}

ClassroomLayout makeDefaultLayout() {
    ClassroomLayout cl;
    cl.id = QStringLiteral("lay-main");
    cl.name = QStringLiteral("示例布局");
    cl.width = 1100;
    cl.height = 700;
    cl.deskSize = 56;
    const double xs[2] = {330, 770};
    const double ys[2] = {230, 470};
    int idx = 0;
    for (int r = 0; r < 2; ++r) {
        for (int c = 0; c < 2; ++c) {
            Slot s;
            s.id = QStringLiteral("s%1").arg(idx + 1);
            s.x = xs[c];
            s.y = ys[r];
            s.rot = 0;
            cl.positions.append(s);
            ++idx;
        }
    }
    return cl;
}

} // namespace

PlainSeatStore::PlainSeatStore(const QString &dataDir, QObject *parent)
    : QObject(parent), m_dataDir(dataDir) {}

QString PlainSeatStore::rootPath(const QString &file) const {
    // 直接使用插件数据目录，覆盖旧版本文件（不再使用 v2 子目录）。
    const QDir root(m_dataDir);
    return file.isEmpty() ? root.absolutePath() : root.filePath(file);
}

QString PlainSeatStore::layoutsDir() const {
    return rootPath(QStringLiteral("layouts"));
}

QString PlainSeatStore::connectionsDir() const {
    return rootPath(QStringLiteral("connections"));
}

QString PlainSeatStore::fullLayoutsDir() const {
    return rootPath(QStringLiteral("full-layouts"));
}

QString PlainSeatStore::dataDir() const {
    return rootPath();
}

QStringList PlainSeatStore::dataFiles() const {
    return {QStringLiteral("people.json"), QStringLiteral("groups.json"),
            QStringLiteral("group-layouts.json"), QStringLiteral("solutions.json"),
            QStringLiteral("solution.json"),
            QStringLiteral("state.json"), QStringLiteral("layouts/"),
            QStringLiteral("full-layouts/"), QStringLiteral("connections/")};
}

bool PlainSeatStore::load() {
    m_loading = true;
    m_people.clear();
    m_groups.clear();
    m_groupLayouts.clear();
    m_layouts.clear();
    m_fullLayouts.clear();
    m_connections.clear();
    m_solution = Solution();
    m_solutions.clear();
    m_state = RuntimeState();
    m_initialLayoutId.clear();
    m_layoutOrder.clear();
    m_currentWeek = -1;
    m_cursorStepId.clear();

    QDir().mkpath(layoutsDir());
    QDir().mkpath(fullLayoutsDir());
    QDir().mkpath(connectionsDir());

    // 直接读取新格式文件；不存在时保持为空。
    QJsonObject obj;
    if (readJsonObject(rootPath(QStringLiteral("people.json")), &obj)) {
        for (const QJsonValue &v : obj.value("items").toArray())
            m_people.append(personFromJson(v.toObject()));
    }
    if (readJsonObject(rootPath(QStringLiteral("groups.json")), &obj)) {
        for (const QJsonValue &v : obj.value("items").toArray())
            m_groups.append(groupFromJson(v.toObject()));
    }
    if (readJsonObject(rootPath(QStringLiteral("group-layouts.json")), &obj)) {
        for (const QJsonValue &v : obj.value("items").toArray())
            m_groupLayouts.append(groupLayoutFromJson(v.toObject()));
    }

    const QFileInfoList layoutEntries =
        QDir(layoutsDir()).entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    for (const QFileInfo &fi : layoutEntries) {
        if (readJsonObject(fi.absoluteFilePath(), &obj)) {
            ClassroomLayout c = layoutFromJson(obj);
            if (!c.id.isEmpty())
                m_layouts.append(c);
        }
    }
    const QFileInfoList fullLayoutEntries = QDir(fullLayoutsDir())
                                                .entryInfoList({QStringLiteral("*.json")},
                                                               QDir::Files, QDir::Name);
    for (const QFileInfo &fi : fullLayoutEntries) {
        if (readJsonObject(fi.absoluteFilePath(), &obj)) {
            FullLayout f = fullLayoutFromJson(obj);
            if (!f.id.isEmpty())
                m_fullLayouts.append(f);
        }
    }
    const QFileInfoList connectionEntries = QDir(connectionsDir())
                                                .entryInfoList({QStringLiteral("*.json")},
                                                               QDir::Files, QDir::Name);
    for (const QFileInfo &fi : connectionEntries) {
        if (readJsonObject(fi.absoluteFilePath(), &obj)) {
            ConnectionRecord c = connectionFromJson(obj);
            if (!c.id.isEmpty())
                m_connections.append(c);
        }
    }
    if (readJsonObject(rootPath(QStringLiteral("solutions.json")), &obj)) {
        const QString activeId = obj.value("activeId").toString();
        for (const QJsonValue &v : obj.value("items").toArray())
            m_solutions.append(solutionFromJson(v.toObject()));
        bool activeFound = false;
        for (const Solution &s : m_solutions) {
            if (!activeId.isEmpty() && s.id == activeId) {
                m_solution = s;
                activeFound = true;
                break;
            }
        }
        if (!activeFound && !m_solutions.isEmpty())
            m_solution = m_solutions.first();
    } else if (readJsonObject(rootPath(QStringLiteral("solution.json")), &obj)) {
        // 兼容旧版本：单方案文件作为第一个解决方案。
        m_solution = solutionFromJson(obj);
    }

    const bool fresh =
        !QFile::exists(rootPath(QStringLiteral("solutions.json"))) &&
        !QFile::exists(rootPath(QStringLiteral("solution.json")));

    if (readJsonObject(rootPath(QStringLiteral("state.json")), &obj)) {
        m_state.layoutId = obj.value("activeLayoutId").toString();
        m_state.assignment = assignmentFromJson(obj.value("assignment").toObject());
        m_state.seats = seatsFromJson(obj.value("seats").toObject());
        m_currentWeek = obj.value("currentWeek").toInt(-1);
        m_cursorStepId = obj.value("cursorStepId").toString();
        m_initialLayoutId = obj.value("initialLayoutId").toString();
        if (m_initialLayoutId.isEmpty()) {
            // 兼容旧存档：仅取初始快照中的布局 id，人员排布仍由当前数据重新派生。
            m_initialLayoutId =
                obj.value("initial").toObject().value("layoutId").toString();
        }
        for (const QJsonValue &v : obj.value("layoutOrder").toArray())
            m_layoutOrder.append(v.toString());
    }

    // 按持久化的顺序重排位置布局；未列出的布局保持原有相对顺序追加在后。
    if (!m_layoutOrder.isEmpty()) {
        QList<ClassroomLayout> ordered;
        QSet<QString> used;
        for (const QString &id : m_layoutOrder) {
            for (const ClassroomLayout &c : m_layouts) {
                if (c.id == id && !used.contains(id)) {
                    ordered.append(c);
                    used.insert(id);
                    break;
                }
            }
        }
        for (const ClassroomLayout &c : m_layouts) {
            if (!used.contains(c.id))
                ordered.append(c);
        }
        m_layouts = ordered;
    }

    // 载入时先清掉历史残留、不再被引用的临时层，避免其出现在布局下拉中。
    const bool pruned = pruneUnreferencedTemporaryLayouts();

    seedIfEmpty();
    syncActiveSolution();
    ensureRuntimeValid();
    sanitizeSeats();
    // 载入后按当前方案重算运行态，丢弃存档中可能与现状不符的旧结果。
    revalidateRuntime();
    if (fresh && !m_fullLayouts.isEmpty()) {
        // 首次使用：用刚生成的初始排布填充完整布局，避免组合步骤执行后清空座位。
        m_fullLayouts.first().assignment = m_state.assignment;
        m_fullLayouts.first().seats = m_state.seats;
    }

    m_loading = false;
    if (fresh || pruned) {
        // 首次使用或清理了残留临时层：立即落盘。
        save();
    }

    emit dataChanged();
    emit layoutChanged();
    emit assignmentChanged();
    emit solutionChanged();
    emit runtimeChanged();
    return true;
}

void PlainSeatStore::seedIfEmpty() {
    if (m_layouts.isEmpty()) {
        m_layouts.append(makeDefaultLayout());
        if (m_initialLayoutId.isEmpty())
            m_initialLayoutId = m_layouts.first().id;
    }
    if (m_fullLayouts.isEmpty()) {
        FullLayout f;
        f.id = newId(QStringLiteral("fl"));
        f.name = QStringLiteral("完整布局1");
        f.positionLayoutId = m_layouts.first().id;
        m_fullLayouts.append(f);
    }
    if (m_solution.steps.isEmpty()) {
        Step step;
        step.id = newStepId(StepKind::StartWeek);
        step.kind = StepKind::StartWeek;
        m_solution.steps.append(step);
    }
}

void PlainSeatStore::ensureRuntimeValid() {
    if (!findClassroomLayout(m_layouts, m_state.layoutId)) {
        m_state.layoutId = m_layouts.isEmpty() ? QString() : m_layouts.first().id;
        if (m_state.assignment.isEmpty())
            resetAssignment();
    }
    // 初始布局失效（被删除/未设置）时回落到当前布局或第一份布局。
    if (!findClassroomLayout(m_layouts, m_initialLayoutId)) {
        if (findClassroomLayout(m_layouts, m_state.layoutId))
            m_initialLayoutId = m_state.layoutId;
        else
            m_initialLayoutId = m_layouts.isEmpty() ? QString() : m_layouts.first().id;
    }
}

void PlainSeatStore::normalizeTemporarySteps() {
    // 反复校正，直到每个临时层都位于其所在周的最后一步；多出的临时层也一并归位。
    for (int pass = 0; pass <= m_solution.steps.size(); ++pass) {
        const QList<WeekBlock> blocks = weekBlocks();
        bool moved = false;
        for (const WeekBlock &block : blocks) {
            for (int i = block.startStep;
                 i <= block.endStep && i < m_solution.steps.size(); ++i) {
                Step &step = m_solution.steps[i];
                if (step.kind != StepKind::SwitchLayout || !step.temporary)
                    continue;
                // 名称由系统按周次维护。
                if (FullLayout *full = fullLayout(step.layoutId))
                    full->name = QStringLiteral("临时层（第%1周）").arg(block.week + 1);
                if (i != block.endStep) {
                    m_solution.steps.move(i, block.endStep);
                    moved = true;
                    break;
                }
            }
            if (moved)
                break;
        }
        if (!moved)
            break;
    }
}

bool PlainSeatStore::pruneUnreferencedTemporaryLayouts() {
    QSet<QString> referenced;
    // 所有解决方案都可能引用临时层，避免切换方案时误删他方案的临时层。
    for (const Solution &solution : solutions()) {
        for (const Step &step : solution.steps) {
            if (!step.layoutId.isEmpty())
                referenced.insert(step.layoutId);
        }
    }
    bool removed = false;
    // 仅清理「临时层」完整布局；普通完整布局可能尚未挂到步骤上，保留。
    for (int i = m_fullLayouts.size() - 1; i >= 0; --i) {
        const FullLayout &f = m_fullLayouts.at(i);
        if (f.name.startsWith(QStringLiteral("临时层")) && !referenced.contains(f.id)) {
            m_fullLayouts.removeAt(i);
            removed = true;
        }
    }
    return removed;
}

bool PlainSeatStore::save() {
    if (m_loading)
        return false;

    // 核心文件。
    QJsonArray items;
    for (const Person &p : m_people)
        items.append(personToJson(p));
    QJsonObject obj;
    obj["version"] = kVersion;
    obj["items"] = items;
    writeJsonObject(rootPath(QStringLiteral("people.json")), obj);

    items = QJsonArray();
    for (const Group &g : m_groups)
        items.append(groupToJson(g));
    obj = QJsonObject();
    obj["version"] = kVersion;
    obj["items"] = items;
    writeJsonObject(rootPath(QStringLiteral("groups.json")), obj);

    items = QJsonArray();
    for (const GroupLayout &l : m_groupLayouts)
        items.append(groupLayoutToJson(l));
    obj = QJsonObject();
    obj["version"] = kVersion;
    obj["items"] = items;
    writeJsonObject(rootPath(QStringLiteral("group-layouts.json")), obj);

    // 每记录一个 JSON。
    writeLayoutFiles();
    writeFullLayoutFiles();
    writeConnectionFiles();

    // 多方案：全部方案与当前方案 id 写入 solutions.json。
    syncActiveSolution();
    QJsonObject solutions;
    solutions["version"] = kVersion;
    solutions["activeId"] = m_solution.id;
    QJsonArray solutionItems;
    for (const Solution &s : m_solutions)
        solutionItems.append(solutionToJson(s));
    solutions["items"] = solutionItems;
    writeJsonObject(rootPath(QStringLiteral("solutions.json")), solutions);

    // 兼容旧读取方：当前方案仍写入 solution.json。
    writeJsonObject(rootPath(QStringLiteral("solution.json")), solutionToJson(m_solution));

    // 运行态最后写；只保存游标与初始布局 id，不保存任何可过期的人员快照。
    QJsonObject state = runtimeToJson(m_state);
    state["version"] = kVersion;
    state["activeLayoutId"] = m_state.layoutId;
    state["currentWeek"] = m_currentWeek;
    state["cursorStepId"] = m_cursorStepId;
    state["initialLayoutId"] = m_initialLayoutId;
    QJsonArray layoutOrder;
    for (const ClassroomLayout &layout : m_layouts)
        layoutOrder.append(layout.id);
    state["layoutOrder"] = layoutOrder;
    return writeJsonObject(rootPath(QStringLiteral("state.json")), state);
}

void PlainSeatStore::writeLayoutFiles() const {
    const QDir dir(layoutsDir());
    const QFileInfoList existing =
        dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    QSet<QString> keep;
    for (const ClassroomLayout &layout : m_layouts) {
        keep.insert(layout.id + QStringLiteral(".json"));
        writeJsonObject(dir.filePath(layout.id + QStringLiteral(".json")),
                        layoutToJson(layout));
    }
    for (const QFileInfo &fi : existing) {
        if (!keep.contains(fi.fileName()))
            QFile::remove(fi.absoluteFilePath());
    }
}

void PlainSeatStore::writeFullLayoutFiles() const {
    const QDir dir(fullLayoutsDir());
    const QFileInfoList existing =
        dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    QSet<QString> keep;
    for (const FullLayout &f : m_fullLayouts) {
        keep.insert(f.id + QStringLiteral(".json"));
        writeJsonObject(dir.filePath(f.id + QStringLiteral(".json")), fullLayoutToJson(f));
    }
    for (const QFileInfo &fi : existing) {
        if (!keep.contains(fi.fileName()))
            QFile::remove(fi.absoluteFilePath());
    }
}

void PlainSeatStore::writeConnectionFiles() const {    const QDir dir(connectionsDir());
    const QFileInfoList existing =
        dir.entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    QSet<QString> keep;
    for (const ConnectionRecord &connection : m_connections) {
        keep.insert(connection.id + QStringLiteral(".json"));
        writeJsonObject(dir.filePath(connection.id + QStringLiteral(".json")),
                        connectionToJson(connection));
    }
    for (const QFileInfo &fi : existing) {
        if (!keep.contains(fi.fileName()))
            QFile::remove(fi.absoluteFilePath());
    }
}

// ---- 提交 ----

void PlainSeatStore::emitAllSignals() {
    emit dataChanged();
    emit layoutChanged();
    emit assignmentChanged();
    emit solutionChanged();
    emit runtimeChanged();
}

void PlainSeatStore::commitPeople() {
    // 人员变动后重新对齐桌位成员（保留已有排布，只补空/清无效）。
    reconcileAssignment();
    revalidateRuntime();
    save();
    emitAllSignals();
}
void PlainSeatStore::commitGroups() {
    // 新增/删除小组后自动落座，避免画布只显示空位。
    reconcileAssignment();
    revalidateRuntime();
    save();
    emitAllSignals();
}
void PlainSeatStore::commitGroupLayouts() {
    reconcileAssignment();
    revalidateRuntime();
    save();
    emitAllSignals();
}
void PlainSeatStore::commitClassroomLayouts() {
    revalidateRuntime();
    save();
    emitAllSignals();
}
void PlainSeatStore::commitFullLayouts() {
    revalidateRuntime();
    save();
    emitAllSignals();
}
void PlainSeatStore::commitLayoutGeometry() {
    revalidateRuntime();
    save();
    emitAllSignals();
}
void PlainSeatStore::commitState() {
    save();
    emitAllSignals();
}
void PlainSeatStore::commitConnections() {
    revalidateRuntime();
    save();
    emitAllSignals();
}
void PlainSeatStore::commitSolution() {
    normalizeTemporarySteps();
    pruneUnreferencedTemporaryLayouts();
    revalidateRuntime();
    save();
    emitAllSignals();
}
void PlainSeatStore::commitAll() {
    reconcileAssignment();
    revalidateRuntime();
    save();
    emitAllSignals();
}
void PlainSeatStore::persistAndNotify() { commitAll(); }

// ---- 查找 ----

Person *PlainSeatStore::person(const QString &id) {
    for (Person &p : m_people)
        if (p.id == id)
            return &p;
    return nullptr;
}
Group *PlainSeatStore::group(const QString &id) {
    for (Group &g : m_groups)
        if (g.id == id)
            return &g;
    return nullptr;
}
GroupLayout *PlainSeatStore::groupLayout(const QString &id) {
    for (GroupLayout &l : m_groupLayouts)
        if (l.id == id)
            return &l;
    return nullptr;
}
ClassroomLayout *PlainSeatStore::classroomLayout(const QString &id) {
    for (ClassroomLayout &l : m_layouts)
        if (l.id == id)
            return &l;
    return nullptr;
}
FullLayout *PlainSeatStore::fullLayout(const QString &id) {
    for (FullLayout &f : m_fullLayouts)
        if (f.id == id)
            return &f;
    return nullptr;
}
ConnectionRecord *PlainSeatStore::connection(const QString &id) {
    for (ConnectionRecord &c : m_connections)
        if (c.id == id)
            return &c;
    return nullptr;
}
Step *PlainSeatStore::stepAt(int index) {
    if (index < 0 || index >= m_solution.steps.size())
        return nullptr;
    return &m_solution.steps[index];
}
ClassroomLayout *PlainSeatStore::activeClassroomLayout() {
    return classroomLayout(m_state.layoutId);
}
const ClassroomLayout *PlainSeatStore::activeClassroomLayout() const {
    return findClassroomLayout(m_layouts, m_state.layoutId);
}

void PlainSeatStore::setActiveClassroomLayoutId(const QString &id) {
    if (!classroomLayout(id) || m_state.layoutId == id)
        return;
    m_state.layoutId = id;
    resetAssignment();
    commitState();
}

QStringList PlainSeatStore::membersOf(const QString &groupId) const {
    QStringList ids;
    for (const Person &p : m_people)
        if (p.groupId == groupId)
            ids.append(p.id);
    return ids;
}

void PlainSeatStore::assignPersonToGroup(const QString &personId, const QString &groupId) {
    if (Person *p = person(personId))
        p->groupId = groupId.isEmpty() ? QString() : groupId;
}

// ---- 运行态排布 ----

void PlainSeatStore::resetAssignment() {
    m_state.assignment.clear();
    m_state.seats.clear();
    const ClassroomLayout *layout = activeClassroomLayout();
    if (!layout)
        return;
    int index = 0;
    for (const Group &g : m_groups) {
        if (index >= layout->positions.size())
            break;
        const QString slotId = layout->positions.at(index).id;
        m_state.assignment.insert(slotId, g.id);
        m_state.seats.insert(slotId, normalizedGroupSeats(g.id, {}));
        ++index;
    }
    sanitizeSeats();
}

void PlainSeatStore::reconcileAssignment() {
    const ClassroomLayout *layout = activeClassroomLayout();
    if (!layout) {
        m_state.assignment.clear();
        m_state.seats.clear();
        return;
    }
    QSet<QString> validSlots;
    for (const Slot &s : layout->positions)
        validSlots.insert(s.id);

    QHash<QString, QString> next;
    QHash<QString, QStringList> nextSeats;
    QSet<QString> placed;
    for (const Slot &s : layout->positions) {
        const QString gid = m_state.assignment.value(s.id);
        if (!gid.isEmpty() && group(gid) && !placed.contains(gid)) {
            next.insert(s.id, gid);
            nextSeats.insert(s.id, normalizedGroupSeats(gid, m_state.seats.value(s.id)));
            placed.insert(gid);
        }
    }
    for (const Group &g : m_groups) {
        if (placed.contains(g.id))
            continue;
        for (const Slot &s : layout->positions) {
            if (next.contains(s.id))
                continue;
            next.insert(s.id, g.id);
            nextSeats.insert(s.id, normalizedGroupSeats(g.id, {}));
            placed.insert(g.id);
            break;
        }
    }
    m_state.assignment = next;
    m_state.seats = nextSeats;
    sanitizeSeats();
}

void PlainSeatStore::reconcileAssignmentAndNotify() {
    reconcileAssignment();
    commitState();
}

QStringList PlainSeatStore::normalizedGroupSeats(const QString &groupId,
                                                 const QStringList &stored) const {
    const QStringList members = membersOf(groupId);
    int deskCount = 0;
    if (const Group *g = findGroup(m_groups, groupId))
        if (const GroupLayout *gl = findGroupLayout(m_groupLayouts, g->layoutId))
            deskCount = gl->desks.size();
    if (deskCount <= 0)
        deskCount = qMax(1, members.size());

    QStringList result;
    for (const QString &id : stored) {
        if (id.isEmpty() || !members.contains(id) || result.contains(id))
            continue;
        result.append(id);
        if (result.size() >= deskCount)
            break;
    }
    for (const QString &id : members) {
        if (result.size() >= deskCount)
            break;
        if (!result.contains(id))
            result.append(id);
    }
    while (result.size() < deskCount)
        result.append(QString());
    while (result.size() > deskCount)
        result.removeLast();
    return result;
}

void PlainSeatStore::sanitizeSeats() {
    const ClassroomLayout *layout = activeClassroomLayout();
    if (!layout) {
        m_state.seats.clear();
        return;
    }
    QHash<QString, QStringList> next;
    for (const Slot &s : layout->positions) {
        const QString gid = m_state.assignment.value(s.id);
        if (gid.isEmpty())
            continue;
        next.insert(s.id, normalizedGroupSeats(gid, m_state.seats.value(s.id)));
    }
    m_state.seats = next;
}

QStringList PlainSeatStore::seatsForSlot(const QString &slotId) const {
    const QString gid = m_state.assignment.value(slotId);
    if (gid.isEmpty())
        return {};
    return normalizedGroupSeats(gid, m_state.seats.value(slotId));
}

bool PlainSeatStore::swapGroupSlots(int fromSlot, int toSlot) {
    const ClassroomLayout *layout = activeClassroomLayout();
    if (!layout || fromSlot < 0 || toSlot < 0 || fromSlot >= layout->positions.size() ||
        toSlot >= layout->positions.size() || fromSlot == toSlot)
        return false;
    const QString a = layout->positions.at(fromSlot).id;
    const QString b = layout->positions.at(toSlot).id;
    const QString gidA = m_state.assignment.value(a);
    const QString gidB = m_state.assignment.value(b);
    QStringList seatsA = m_state.seats.value(a);
    QStringList seatsB = m_state.seats.value(b);

    if (gidB.isEmpty())
        m_state.assignment.remove(a);
    else
        m_state.assignment.insert(a, gidB);
    if (gidA.isEmpty())
        m_state.assignment.remove(b);
    else
        m_state.assignment.insert(b, gidA);

    if (gidB.isEmpty())
        m_state.seats.remove(a);
    else
        m_state.seats.insert(a, seatsB);
    if (gidA.isEmpty())
        m_state.seats.remove(b);
    else
        m_state.seats.insert(b, seatsA);

    sanitizeSeats();
    commitState();
    return true;
}

bool PlainSeatStore::movePersonToSeat(const QString &personId, int fromSlot, int fromDesk,
                                      int toSlot, int toDesk) {
    const ClassroomLayout *layout = activeClassroomLayout();
    if (!layout || toSlot < 0 || toSlot >= layout->positions.size() || toDesk < 0)
        return false;
    Person *moved = person(personId);
    if (!moved)
        return false;
    const QString toSlotId = layout->positions.at(toSlot).id;
    const QString toGroup = m_state.assignment.value(toSlotId);
    if (toGroup.isEmpty())
        return false;

    QStringList targetSeats = normalizedGroupSeats(toGroup, m_state.seats.value(toSlotId));
    if (toDesk >= targetSeats.size())
        return false;
    const QString replaced = targetSeats.at(toDesk);

    if (fromSlot < 0) {
        // 从未分组人员拖入：只放入目标空桌，原桌若有人则送回未分组。
        if (!replaced.isEmpty() && replaced != personId)
            if (Person *p = person(replaced))
                p->groupId.clear();
        targetSeats[toDesk] = personId;
        moved->groupId = toGroup;
        m_state.seats.insert(toSlotId, targetSeats);
        sanitizeSeats();
        commitState();
        return true;
    }

    if (fromSlot >= layout->positions.size())
        return false;
    const QString fromSlotId = layout->positions.at(fromSlot).id;
    const QString fromGroup = m_state.assignment.value(fromSlotId);
    if (fromGroup.isEmpty())
        return false;
    QStringList sourceSeats = normalizedGroupSeats(fromGroup, m_state.seats.value(fromSlotId));
    if (fromDesk < 0 || fromDesk >= sourceSeats.size())
        return false;

    const QString original = sourceSeats.at(fromDesk);
    if (original != personId)
        return false;

    targetSeats[toDesk] = personId;
    moved->groupId = toGroup;
    if (fromSlotId == toSlotId) {
        // 同一小组内换桌：targetSeats 与 sourceSeats 来自同一个位点，必须合并后一次写入，
        // 否则后写的 sourceSeats 会覆盖掉刚放到目标桌位的成员（表现为拖到空桌后人员丢失）。
        targetSeats[fromDesk] = replaced.isEmpty() ? QString() : replaced;
        m_state.seats.insert(toSlotId, targetSeats);
    } else {
        sourceSeats[fromDesk] = replaced.isEmpty() ? QString() : replaced;
        if (!replaced.isEmpty()) {
            if (Person *other = person(replaced))
                other->groupId = fromGroup;
        }
        m_state.seats.insert(toSlotId, targetSeats);
        m_state.seats.insert(fromSlotId, sourceSeats);
    }
    sanitizeSeats();
    commitState();
    return true;
}

// ---- 记录 CRUD ----

QString PlainSeatStore::newId(const QString &prefix) {
    return prefix + QLatin1Char('-') +
           QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
}

ClassroomLayout *PlainSeatStore::createClassroomLayout(const QString &name, QString *error) {
    Q_UNUSED(error);
    ClassroomLayout layout;
    if (const ClassroomLayout *current = activeClassroomLayout()) {
        layout = *current;
        for (Slot &s : layout.positions)
            s.id = newId(QStringLiteral("s"));
    } else {
        layout = makeDefaultLayout();
    }
    layout.id = newId(QStringLiteral("lay"));
    layout.name = name.trimmed().isEmpty()
                      ? QStringLiteral("布局%1").arg(m_layouts.size() + 1)
                      : name.trimmed();
    m_layouts.append(layout);
    commitClassroomLayouts();
    return &m_layouts.last();
}

bool PlainSeatStore::renameClassroomLayout(const QString &id, const QString &name,
                                           QString *error) {
    ClassroomLayout *layout = classroomLayout(id);
    if (!layout) {
        if (error)
            *error = QStringLiteral("布局不存在");
        return false;
    }
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        if (error)
            *error = QStringLiteral("布局名不能为空");
        return false;
    }
    layout->name = trimmed;
    commitClassroomLayouts();
    return true;
}

int PlainSeatStore::layoutReferenceCount(const QString &layoutId) const {
    int count = 0;
    for (const ConnectionRecord &c : m_connections) {
        if (c.fromLayoutId == layoutId)
            ++count;
        if (c.toLayoutId == layoutId)
            ++count;
    }
    for (const FullLayout &f : m_fullLayouts) {
        if (f.positionLayoutId == layoutId)
            ++count;
    }
    return count;
}

bool PlainSeatStore::removeClassroomLayout(const QString &id, QString *error) {
    const int refs = layoutReferenceCount(id);
    if (refs > 0) {
        if (error)
            *error = QStringLiteral("该位置布局仍被 %1 处连线或完整布局引用，无法删除").arg(refs);
        return false;
    }
    for (int i = 0; i < m_layouts.size(); ++i) {
        if (m_layouts.at(i).id != id)
            continue;
        m_layouts.removeAt(i);
        if (m_state.layoutId == id) {
            m_state.layoutId = m_layouts.isEmpty() ? QString() : m_layouts.first().id;
            resetAssignment();
        }
        commitClassroomLayouts();
        emit assignmentChanged();
        return true;
    }
    if (error)
        *error = QStringLiteral("布局不存在");
    return false;
}

// ---- 完整布局 ----

FullLayout *PlainSeatStore::createFullLayout(const QString &name,
                                             const QString &positionLayoutId,
                                             QString *error) {
    QString posId = positionLayoutId;
    if (posId.isEmpty()) {
        if (!m_state.layoutId.isEmpty() && classroomLayout(m_state.layoutId))
            posId = m_state.layoutId;
        else if (!m_layouts.isEmpty())
            posId = m_layouts.first().id;
    }
    if (posId.isEmpty() || !classroomLayout(posId)) {
        if (error)
            *error = QStringLiteral("请先创建位置布局");
        return nullptr;
    }
    FullLayout f;
    f.id = newId(QStringLiteral("fl"));
    f.name = name.trimmed().isEmpty()
                 ? QStringLiteral("完整布局%1").arg(m_fullLayouts.size() + 1)
                 : name.trimmed();
    f.positionLayoutId = posId;
    if (posId == m_state.layoutId) {
        f.assignment = m_state.assignment;
        f.seats = m_state.seats;
    }
    m_fullLayouts.append(f);
    commitFullLayouts();
    return &m_fullLayouts.last();
}

bool PlainSeatStore::renameFullLayout(const QString &id, const QString &name, QString *error) {
    FullLayout *f = fullLayout(id);
    if (!f) {
        if (error)
            *error = QStringLiteral("完整布局不存在");
        return false;
    }
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        if (error)
            *error = QStringLiteral("完整布局名不能为空");
        return false;
    }
    f->name = trimmed;
    commitFullLayouts();
    return true;
}

bool PlainSeatStore::removeFullLayout(const QString &id, QString *error) {
    // 查找引用该完整布局的全部步骤（含其他解决方案），删除前明确提示。
    const QStringList references = fullLayoutReferences(id);
    if (!references.isEmpty()) {
        if (error)
            *error = QStringLiteral("该完整布局仍被引用：%1，无法删除")
                         .arg(references.join(QStringLiteral("；")));
        return false;
    }
    for (int i = 0; i < m_fullLayouts.size(); ++i) {
        if (m_fullLayouts.at(i).id == id) {
            m_fullLayouts.removeAt(i);
            commitFullLayouts();
            return true;
        }
    }
    if (error)
        *error = QStringLiteral("完整布局不存在");
    return false;
}

bool PlainSeatStore::setFullLayoutPositionLayout(const QString &id,
                                                 const QString &positionLayoutId,
                                                 QString *error) {
    FullLayout *f = fullLayout(id);
    if (!f) {
        if (error)
            *error = QStringLiteral("完整布局不存在");
        return false;
    }
    if (f->positionLayoutId == positionLayoutId)
        return true;
    const ClassroomLayout *oldLayout = classroomLayout(f->positionLayoutId);
    const ClassroomLayout *newLayout = classroomLayout(positionLayoutId);
    if (!newLayout) {
        if (error)
            *error = QStringLiteral("位置布局不存在");
        return false;
    }
    // 按位点顺序迁移小组，但保留所有小组：切换到位点更少的布局时多出的组暂时无位点，
    // 切回位点更多的布局时仍能按原顺序恢复，不会丢失。
    QStringList ordered;
    QHash<QString, QStringList> oldSeats;
    if (oldLayout) {
        for (const Slot &s : oldLayout->positions) {
            const QString gid = f->assignment.value(s.id);
            if (gid.isEmpty() || ordered.contains(gid))
                continue;
            ordered.append(gid);
            oldSeats.insert(gid, normalizedGroupSeats(gid, f->seats.value(s.id)));
        }
    }
    for (const Group &g : m_groups) {
        if (!ordered.contains(g.id))
            ordered.append(g.id);
    }

    QHash<QString, QString> assignment;
    QHash<QString, QStringList> seats;
    int index = 0;
    for (const QString &gid : ordered) {
        if (index >= newLayout->positions.size())
            break;
        const QString newId = newLayout->positions.at(index).id;
        assignment.insert(newId, gid);
        seats.insert(newId, oldSeats.value(gid, normalizedGroupSeats(gid, {})));
        ++index;
    }
    f->positionLayoutId = positionLayoutId;
    f->assignment = assignment;
    f->seats = seats;
    commitFullLayouts();
    return true;
}

bool PlainSeatStore::swapGroupSlotsInFullLayout(const QString &fullLayoutId, int fromSlot,                                                int toSlot) {
    FullLayout *f = fullLayout(fullLayoutId);
    if (!f)
        return false;
    const ClassroomLayout *layout = classroomLayout(f->positionLayoutId);
    if (!layout || fromSlot < 0 || toSlot < 0 || fromSlot >= layout->positions.size() ||
        toSlot >= layout->positions.size() || fromSlot == toSlot)
        return false;
    const QString a = layout->positions.at(fromSlot).id;
    const QString b = layout->positions.at(toSlot).id;
    const QString gidA = f->assignment.value(a);
    const QString gidB = f->assignment.value(b);
    const QStringList seatsA = f->seats.value(a);
    const QStringList seatsB = f->seats.value(b);
    if (gidB.isEmpty())
        f->assignment.remove(a);
    else
        f->assignment.insert(a, gidB);
    if (gidA.isEmpty())
        f->assignment.remove(b);
    else
        f->assignment.insert(b, gidA);
    if (gidB.isEmpty())
        f->seats.remove(a);
    else
        f->seats.insert(a, seatsB);
    if (gidA.isEmpty())
        f->seats.remove(b);
    else
        f->seats.insert(b, seatsA);
    commitFullLayouts();
    return true;
}

bool PlainSeatStore::movePersonInFullLayout(const QString &fullLayoutId,
                                            const QString &personId, int fromSlot,
                                            int fromDesk, int toSlot, int toDesk) {
    FullLayout *f = fullLayout(fullLayoutId);
    if (!f)
        return false;
    const ClassroomLayout *layout = classroomLayout(f->positionLayoutId);
    if (!layout || toSlot < 0 || toSlot >= layout->positions.size() || toDesk < 0)
        return false;
    const QString toSlotId = layout->positions.at(toSlot).id;
    const QString toGroup = f->assignment.value(toSlotId);
    if (toGroup.isEmpty())
        return false;
    QStringList target = normalizedGroupSeats(toGroup, f->seats.value(toSlotId));
    if (toDesk >= target.size())
        return false;
    const QString replaced = target.at(toDesk);

    if (fromSlot < 0) {
        target[toDesk] = personId;
        f->seats.insert(toSlotId, target);
        commitFullLayouts();
        return true;
    }
    if (fromSlot >= layout->positions.size())
        return false;
    const QString fromSlotId = layout->positions.at(fromSlot).id;
    const QString fromGroup = f->assignment.value(fromSlotId);
    if (fromGroup.isEmpty())
        return false;
    QStringList source = normalizedGroupSeats(fromGroup, f->seats.value(fromSlotId));
    if (fromDesk < 0 || fromDesk >= source.size() || source.at(fromDesk) != personId)
        return false;

    target[toDesk] = personId;
    if (fromSlotId == toSlotId) {
        target[fromDesk] = replaced;
        f->seats.insert(toSlotId, target);
    } else {
        source[fromDesk] = replaced;
        f->seats.insert(toSlotId, target);
        f->seats.insert(fromSlotId, source);
    }
    commitFullLayouts();
    return true;
}

ConnectionRecord *PlainSeatStore::createConnection(const QString &name, QString *error) {    if (m_layouts.isEmpty()) {
        if (error)
            *error = QStringLiteral("请先创建布局");
        return nullptr;
    }
    ConnectionRecord connection;
    connection.id = newId(QStringLiteral("con"));
    connection.name = name.trimmed().isEmpty()
                          ? QStringLiteral("连线%1").arg(m_connections.size() + 1)
                          : name.trimmed();
    connection.fromLayoutId = m_state.layoutId.isEmpty() ? m_layouts.first().id
                                                        : m_state.layoutId;
    connection.toLayoutId = connection.fromLayoutId;
    m_connections.append(connection);
    commitConnections();
    return &m_connections.last();
}

bool PlainSeatStore::renameConnection(const QString &id, const QString &name, QString *error) {
    ConnectionRecord *connection = this->connection(id);
    if (!connection) {
        if (error)
            *error = QStringLiteral("连线不存在");
        return false;
    }
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        if (error)
            *error = QStringLiteral("连线名不能为空");
        return false;
    }
    connection->name = trimmed;
    commitConnections();
    return true;
}

bool PlainSeatStore::removeConnection(const QString &id, QString *error) {
    // 引用检查覆盖所有解决方案，删除前明确提示。
    const QStringList refs = connectionReferences(id);
    if (!refs.isEmpty()) {
        if (error)
            *error = QStringLiteral("该连线仍被引用：%1，无法删除")
                         .arg(refs.join(QStringLiteral("；")));
        return false;
    }
    for (int i = 0; i < m_connections.size(); ++i) {
        if (m_connections.at(i).id != id)
            continue;
        m_connections.removeAt(i);
        commitConnections();
        return true;
    }
    if (error)
        *error = QStringLiteral("连线不存在");
    return false;
}

bool PlainSeatStore::setConnectionEndpoints(const QString &id, const QString &fromLayoutId,
                                            const QString &toLayoutId, QString *error) {
    ConnectionRecord *connection = this->connection(id);
    if (!connection) {
        if (error)
            *error = QStringLiteral("连线不存在");
        return false;
    }
    if (!classroomLayout(fromLayoutId) || !classroomLayout(toLayoutId)) {
        if (error)
            *error = QStringLiteral("连线引用的布局不存在");
        return false;
    }
    if (connection->fromLayoutId == fromLayoutId && connection->toLayoutId == toLayoutId)
        return true;
    connection->fromLayoutId = fromLayoutId;
    connection->toLayoutId = toLayoutId;
    // 端点改变后旧序号不再有效，清空连线。
    connection->edges.clear();
    commitConnections();
    return true;
}

bool PlainSeatStore::setConnectionEdge(const QString &connectionId, int from, int to,
                                       QString *error) {
    ConnectionRecord *record = this->connection(connectionId);
    if (!record) {
        if (error)
            *error = QStringLiteral("连线不存在");
        return false;
    }
    const ClassroomLayout *fromLayout = classroomLayout(record->fromLayoutId);
    const ClassroomLayout *toLayout = classroomLayout(record->toLayoutId);
    if (!fromLayout || !toLayout || from < 0 || from >= fromLayout->positions.size() ||
        to < 0 || to >= toLayout->positions.size()) {
        if (error)
            *error = QStringLiteral("连线端点越界");
        return false;
    }
    for (int i = record->edges.size() - 1; i >= 0; --i) {
        const Edge &e = record->edges.at(i);
        if (e.from == from || e.to == to)
            record->edges.removeAt(i);
    }
    record->edges.append(Edge{from, to});
    commitConnections();
    return true;
}

bool PlainSeatStore::removeConnectionEdge(const QString &connectionId, int edgeIndex) {
    ConnectionRecord *record = this->connection(connectionId);
    if (!record || edgeIndex < 0 || edgeIndex >= record->edges.size())
        return false;
    record->edges.removeAt(edgeIndex);
    commitConnections();
    return true;
}

// ---- 步骤 ----

QString PlainSeatStore::newStepId(StepKind kind) {
    QString prefix = QStringLiteral("stp");
    if (kind == StepKind::StartWeek)
        prefix = QStringLiteral("week");
    else if (kind == StepKind::SwapSeats)
        prefix = QStringLiteral("swap");
    return newId(prefix);
}

int PlainSeatStore::insertStep(StepKind kind, int index, QString *error) {
    Step step;
    step.id = newStepId(kind);
    step.kind = kind;
    if (kind == StepKind::SwitchLayout) {
        if (m_layouts.isEmpty()) {
            if (error)
                *error = QStringLiteral("请先创建位置布局");
            return -1;
        }
        if (m_fullLayouts.isEmpty()) {
            // 组合必须引用完整布局；没有时以当前排布创建一份。
            FullLayout f;
            f.id = newId(QStringLiteral("fl"));
            f.name = QStringLiteral("完整布局1");
            f.positionLayoutId = m_state.layoutId.isEmpty() ? m_layouts.first().id
                                                           : m_state.layoutId;
            if (f.positionLayoutId == m_state.layoutId) {
                f.assignment = m_state.assignment;
                f.seats = m_state.seats;
            }
            m_fullLayouts.append(f);
        }
        step.layoutId = m_fullLayouts.first().id;
    } else if (kind == StepKind::SwapSeats) {
        // 允许先插入换座步骤、再在右侧新建连线；有连线时默认引用第一条。
        // 布局参数（要求布局/目标布局）由连线记录携带，步骤只引用连线。
        if (!m_connections.isEmpty())
            step.connectionId = m_connections.first().id;
    }
    if (index < 0 || index > m_solution.steps.size())
        index = m_solution.steps.size();
    m_solution.steps.insert(index, step);
    commitSolution();
    return index;
}

int PlainSeatStore::duplicateStep(int index, QString *error) {
    if (index < 0 || index >= m_solution.steps.size()) {
        if (error)
            *error = QStringLiteral("步骤不存在");
        return -1;
    }
    Step copy = m_solution.steps.at(index);
    copy.id = newStepId(copy.kind);
    m_solution.steps.insert(index + 1, copy);
    commitSolution();
    return index + 1;
}

bool PlainSeatStore::removeStep(int index, QString *error) {
    if (index < 0 || index >= m_solution.steps.size()) {
        if (error)
            *error = QStringLiteral("步骤不存在");
        return false;
    }
    m_solution.steps.removeAt(index);
    if (m_cursorStepId == m_solution.steps.value(index).id)
        m_cursorStepId.clear();
    commitSolution();
    return true;
}

bool PlainSeatStore::moveStep(int from, int to) {
    if (from < 0 || from >= m_solution.steps.size() || to < 0 || to >= m_solution.steps.size())
        return false;
    m_solution.steps.move(from, to);
    // 提交时统一校正：临时层始终位于其所在周末尾并按周次改名，
    // 因此把其它步骤移到临时层下面也无法绕过限制。
    commitSolution();
    return true;
}

QList<WeekBlock> PlainSeatStore::weekBlocks() const {
    return plainseat::engine::weekBlocks(m_solution.steps);
}

int PlainSeatStore::temporaryStepIndex(int week) const {
    const QList<WeekBlock> blocks = weekBlocks();
    if (week < 0 || week >= blocks.size())
        return -1;
    const WeekBlock &block = blocks.at(week);
    for (int i = block.startStep; i <= block.endStep && i < m_solution.steps.size(); ++i) {
        const Step &step = m_solution.steps.at(i);
        if (step.kind == StepKind::SwitchLayout && step.temporary)
            return i;
    }
    return -1;
}

QString PlainSeatStore::ensureTemporaryForDrag(int week, QString *error) {
    const QList<WeekBlock> blocks = weekBlocks();
    if (blocks.isEmpty()) {
        if (error)
            *error = QStringLiteral("方案中没有任何「开启下一周」，无法创建临时层");
        return QString();
    }
    if (week < 0)
        week = 0;
    if (week >= blocks.size())
        week = blocks.size() - 1;

    if (const int existing = temporaryStepIndex(week); existing >= 0) {
        const Step *step = m_solution.steps.constData() + existing;
        if (FullLayout *full = fullLayout(step->layoutId))
            return full->id;
    }

    // 以当前显示中的排布（运行态）为起点创建临时层。
    if (m_state.layoutId.isEmpty() || m_state.assignment.isEmpty()) {
        if (error)
            *error = QStringLiteral("当前没有可用的排布");
        return QString();
    }
    FullLayout temp;
    temp.id = newId(QStringLiteral("fl"));
    temp.name = QStringLiteral("临时层（第%1周）").arg(week + 1);
    temp.positionLayoutId = m_state.layoutId;
    temp.assignment = m_state.assignment;
    temp.seats = m_state.seats;
    m_fullLayouts.append(temp);

    Step step;
    step.id = newStepId(StepKind::SwitchLayout);
    step.kind = StepKind::SwitchLayout;
    step.layoutId = temp.id;
    step.applyMembers = true;
    step.temporary = true;
    const int insertAt = qMin(blocks.at(week).endStep + 1, m_solution.steps.size());
    m_solution.steps.insert(insertAt, step);
    commitSolution();
    return temp.id;
}

void PlainSeatStore::moveTemporaryStepToWeekEnd(int week) {
    const QList<WeekBlock> blocks = weekBlocks();
    if (week < 0 || week >= blocks.size())
        return;
    const int index = temporaryStepIndex(week);
    if (index < 0)
        return;
    const int target = blocks.at(week).endStep;
    if (index == target)
        return;
    m_solution.steps.move(index, target);
    commitSolution();
}

bool PlainSeatStore::applyLayoutToTemporaryLayer(const QString &layoutId, int week,
                                                 QString *error) {
    const ClassroomLayout *target = findClassroomLayout(m_layouts, layoutId);
    if (!target) {
        if (error)
            *error = QStringLiteral("布局不存在");
        return false;
    }
    if (weekBlocks().isEmpty()) {
        if (error)
            *error = QStringLiteral("方案中没有任何「开启下一周」，无法创建临时层");
        return false;
    }
    const QString fullId = ensureTemporaryForDrag(week, error);
    if (fullId.isEmpty())
        return false;
    FullLayout *f = fullLayout(fullId);
    if (!f)
        return false;
    if (f->positionLayoutId == layoutId)
        return true;

    // 小组顺序沿用临时层当前的顺序；未出现的组追加到末尾。
    QStringList ordered;
    if (const ClassroomLayout *cur = findClassroomLayout(m_layouts, f->positionLayoutId)) {
        for (const Slot &s : cur->positions) {
            const QString gid = f->assignment.value(s.id);
            if (!gid.isEmpty() && !ordered.contains(gid))
                ordered.append(gid);
        }
    }
    for (const Group &g : m_groups)
        if (!ordered.contains(g.id))
            ordered.append(g.id);

    // 保留各组原有座位顺序，切换布局时组内顺序不丢。
    QHash<QString, QStringList> oldSeats;
    for (auto it = f->assignment.constBegin(); it != f->assignment.constEnd(); ++it) {
        if (it.value().isEmpty() || oldSeats.contains(it.value()))
            continue;
        oldSeats.insert(it.value(),
                        normalizedGroupSeats(it.value(), f->seats.value(it.key())));
    }

    f->positionLayoutId = layoutId;
    f->assignment.clear();
    f->seats.clear();
    int index = 0;
    for (const QString &gid : ordered) {
        if (index >= target->positions.size())
            break;
        const QString slotId = target->positions.at(index).id;
        f->assignment.insert(slotId, gid);
        f->seats.insert(slotId, oldSeats.value(gid, normalizedGroupSeats(gid, {})));
        ++index;
    }

    moveTemporaryStepToWeekEnd(week);
    commitFullLayouts();  // 运行态会重新叠加临时层显示
    return true;
}

bool PlainSeatStore::persistTemporaryStep(int index, QString *error) {
    Step *step = stepAt(index);
    if (!step || step->kind != StepKind::SwitchLayout || !step->temporary) {
        if (error)
            *error = QStringLiteral("当前步骤不是临时层");
        return false;
    }
    step->temporary = false;
    if (FullLayout *full = fullLayout(step->layoutId))
        full->name = QStringLiteral("完整布局%1").arg(m_fullLayouts.size());
    commitSolution();
    return true;
}

// ---- 周执行 ----

void PlainSeatStore::buildContext(plainseat::engine::Context *ctx) {
    m_groupMembersCache.clear();
    for (const Group &g : m_groups)
        m_groupMembersCache.insert(g.id, membersOf(g.id));
    ctx->layouts = &m_layouts;
    ctx->fullLayouts = &m_fullLayouts;
    ctx->connections = &m_connections;
    ctx->groupMembers = &m_groupMembersCache;
}

RuntimeState PlainSeatStore::initialState() const {
    // 初始排布由「初始位置布局 + 小组顺序 + 组内默认座位」纯派生，绝不使用历史快照。
    RuntimeState state;
    const ClassroomLayout *layout = findClassroomLayout(m_layouts, m_initialLayoutId);
    if (!layout)
        layout = findClassroomLayout(m_layouts, m_state.layoutId);
    if (!layout && !m_layouts.isEmpty())
        layout = &m_layouts.first();
    if (!layout)
        return state;
    state.layoutId = layout->id;
    int index = 0;
    for (const Group &g : m_groups) {
        if (index >= layout->positions.size())
            break;
        const QString slotId = layout->positions.at(index).id;
        state.assignment.insert(slotId, g.id);
        state.seats.insert(slotId, normalizedGroupSeats(g.id, {}));
        ++index;
    }
    return state;
}

void PlainSeatStore::revalidateRuntime() {
    const QList<WeekBlock> blocks = weekBlocks();
    if (m_currentWeek >= 0) {
        if (blocks.isEmpty()) {
            m_currentWeek = -1;
            m_cursorStepId.clear();
            m_state = initialState();
        } else {
            if (m_currentWeek >= blocks.size())
                m_currentWeek = blocks.size() - 1;
            const int endStep = blocks.at(m_currentWeek).endStep;
            plainseat::engine::Context ctx;
            buildContext(&ctx);
            QStringList warnings;
            m_state = stateUpToStep(endStep, &ctx, &warnings);
            m_cursorStepId = m_solution.steps.value(endStep).id;
        }
    }
    // 临时层只叠加到显示上，不参与上面的布局计算。
    applyTemporaryOverlay();
}

void PlainSeatStore::applyTemporaryOverlay() {
    const int week = m_currentWeek >= 0 ? m_currentWeek : 0;
    const int index = temporaryStepIndex(week);
    if (index < 0)
        return;
    const Step &step = m_solution.steps.at(index);
    if (step.kind != StepKind::SwitchLayout)
        return;
    const FullLayout *full = findFullLayout(m_fullLayouts, step.layoutId);
    if (!full || !findClassroomLayout(m_layouts, full->positionLayoutId))
        return;
    m_state.layoutId = full->positionLayoutId;
    m_state.assignment = full->assignment;
    m_state.seats = full->seats;
}

RuntimeState PlainSeatStore::stateUpToStep(int lastIndex, plainseat::engine::Context *ctx,
                                          QStringList *warnings,
                                          QString *pendingError) const {
    RuntimeState state = initialState();
    const int last = qMin(lastIndex, m_solution.steps.size() - 1);
    QString pending;
    for (int i = 0; i <= last; ++i) {
        const Step &step = m_solution.steps.at(i);
        if (step.kind == StepKind::StartWeek || step.temporary)
            continue;  // 临时层不参与布局改变的计算
        QString error;
        if (!plainseat::engine::applyStep(step, *ctx, &state, warnings, &error)) {
            // 容错：失败步骤不改变状态，继续推算，让后续组合法能重新确立布局，
            // 否则修改方案后画布无法及时反映被修正后的结果。
            if (pending.isEmpty())
                pending = error;
            if (warnings)
                warnings->append(error);
            continue;
        }
        // 组合法成功套用完整布局，清除此前累积的错误。
        if (step.kind == StepKind::SwitchLayout)
            pending.clear();
    }
    if (pendingError)
        *pendingError = pending;
    return state;
}

QHash<int, PlainSeatProblem> PlainSeatStore::stepFailures() {
    QHash<int, PlainSeatProblem> failures;
    if (m_solution.steps.isEmpty())
        return failures;
    // 每个步骤所属的周次，用于说明错误来源。
    QVector<int> weekOf(m_solution.steps.size(), -1);
    for (const WeekBlock &block : weekBlocks())
        for (int i = block.startStep; i <= block.endStep && i < weekOf.size(); ++i)
            weekOf[i] = block.week;

    plainseat::engine::Context ctx;
    buildContext(&ctx);
    RuntimeState state = initialState();
    QString pendingError;  // 尚未被组合法清除的错误
    int pendingWeek = -1;
    for (int i = 0; i < m_solution.steps.size(); ++i) {
        const Step &step = m_solution.steps.at(i);
        if (step.kind == StepKind::StartWeek || step.temporary)
            continue;
        QString error;
        QStringList warnings;
        if (plainseat::engine::applyStep(step, ctx, &state, &warnings, &error)) {
            // 组合法成功套用完整布局，重新确立状态并清除此前累积的错误。
            if (step.kind == StepKind::SwitchLayout) {
                pendingError.clear();
                pendingWeek = -1;
            }
            continue;
        }
        // 出错后不中断模拟，继续向后执行，以便标记错误延续到的后续步骤。
        const QString ownError = error.isEmpty() ? QStringLiteral("执行失败") : error;
        PlainSeatProblem problem;
        if (!pendingError.isEmpty()) {
            // 前面的错误尚未清除：本步骤本身未必无效，只是被禁用（显示 ?）。
            problem.ownError = false;
            problem.reason = QStringLiteral("受第 %1 周错误牵连：%2")
                                 .arg(pendingWeek + 1)
                                 .arg(ownError);
        } else {
            // 本步骤自身不可用（显示 ✕）。
            problem.ownError = true;
            problem.reason = ownError;
            pendingError = ownError;
            pendingWeek = weekOf.value(i, 0);
        }
        failures.insert(i, problem);
    }
    return failures;
}

QHash<int, PlainSeatProblem> PlainSeatStore::weekProblems() {
    QHash<int, PlainSeatProblem> problems;
    const QList<WeekBlock> blocks = weekBlocks();
    if (blocks.isEmpty())
        return problems;

    // 容错模拟：某步失败后继续向后执行，用于判断“错误是否已被组合法清除”。
    plainseat::engine::Context ctx;
    buildContext(&ctx);
    RuntimeState state = initialState();
    QString pendingError;  // 尚未清除的错误（跨周延续）
    int pendingWeek = -1;  // 错误最初发生的周次

    for (const WeekBlock &block : blocks) {
        for (int i = block.startStep; i <= block.endStep && i < m_solution.steps.size(); ++i) {
            const Step &step = m_solution.steps.at(i);
            if (step.kind == StepKind::StartWeek || step.temporary)
                continue;
            QString error;
            QStringList warnings;
            const bool ok = plainseat::engine::applyStep(step, ctx, &state, &warnings, &error);
            if (ok) {
                // 组合法成功套用完整布局，重新确立已知状态，清除之前累积的错误。
                if (step.kind == StepKind::SwitchLayout) {
                    pendingError.clear();
                    pendingWeek = -1;
                }
                continue;
            }
            if (pendingError.isEmpty()) {
                pendingError = error;
                pendingWeek = block.week;
            }
        }

        // 只看周末状态：本周内即使出过错，只要后来被组合法修正、周末无未清除错误，
        // 该周即可用；错误延续到周末才判为不可用。
        if (!pendingError.isEmpty()) {
            PlainSeatProblem problem;
            problem.ownError = (pendingWeek == block.week);
            problem.reason =
                problem.ownError
                    ? pendingError
                    : QStringLiteral("受第 %1 周错误牵连：%2")
                          .arg(pendingWeek + 1)
                          .arg(pendingError);
            problems.insert(block.week, problem);
        }
    }
    return problems;
}

// ---- 解决方案 ----

void PlainSeatStore::syncActiveSolution() {
    for (Solution &s : m_solutions) {
        if (s.id == m_solution.id) {
            s = m_solution;
            return;
        }
    }
    m_solutions.append(m_solution);
}

QList<Solution> PlainSeatStore::solutions() const {
    QList<Solution> all;
    bool activeFound = false;
    for (const Solution &s : m_solutions) {
        if (s.id == m_solution.id) {
            all.append(m_solution);
            activeFound = true;
        } else {
            all.append(s);
        }
    }
    if (!activeFound)
        all.append(m_solution);
    return all;
}

bool PlainSeatStore::createSolution(QString *error) {
    Q_UNUSED(error);
    syncActiveSolution();

    Solution s;
    s.id = newId(QStringLiteral("sol"));
    QSet<QString> names;
    for (const Solution &x : m_solutions)
        names.insert(x.name);
    int n = m_solutions.size() + 1;
    QString name;
    do {
        name = QStringLiteral("解决方案%1").arg(n++);
    } while (names.contains(name));
    s.name = name;
    // 新方案至少包含一个「开启下一周」，便于直接编辑。
    Step step;
    step.id = newStepId(StepKind::StartWeek);
    step.kind = StepKind::StartWeek;
    s.steps.append(step);
    m_solutions.append(s);

    m_solution = s;
    m_state = initialState();
    m_currentWeek = -1;
    m_cursorStepId.clear();
    normalizeTemporarySteps();
    save();
    emitAllSignals();
    return true;
}

bool PlainSeatStore::setActiveSolution(const QString &id, QString *error) {
    if (id.isEmpty() || id == m_solution.id)
        return true;
    syncActiveSolution();
    const Solution *target = nullptr;
    for (const Solution &s : m_solutions) {
        if (s.id == id) {
            target = &s;
            break;
        }
    }
    if (!target) {
        if (error)
            *error = QStringLiteral("解决方案不存在");
        return false;
    }

    m_solution = *target;
    // 换方案后运行进度不再适用，回到初始排布。
    m_state = initialState();
    m_currentWeek = -1;
    m_cursorStepId.clear();
    normalizeTemporarySteps();
    revalidateRuntime();
    save();
    emitAllSignals();
    return true;
}

QStringList PlainSeatStore::fullLayoutReferences(const QString &id) const {
    QStringList result;
    for (const Solution &s : solutions()) {
        QStringList steps;
        for (int i = 0; i < s.steps.size(); ++i) {
            const Step &step = s.steps.at(i);
            if (step.kind == StepKind::SwitchLayout && step.layoutId == id)
                steps.append(QString::number(i + 1));
        }
        if (!steps.isEmpty())
            result.append(QStringLiteral("「%1」第 %2 步")
                              .arg(s.name, steps.join(QStringLiteral("、"))));
    }
    return result;
}

bool PlainSeatStore::fullLayoutReferencedByOtherSolutions(const QString &id) const {
    for (const Solution &s : solutions()) {
        if (s.id == m_solution.id)
            continue;
        for (const Step &step : s.steps) {
            if (step.kind == StepKind::SwitchLayout && step.layoutId == id)
                return true;
        }
    }
    return false;
}

QStringList PlainSeatStore::connectionReferences(const QString &id) const {
    QStringList result;
    for (const Solution &s : solutions()) {
        QStringList steps;
        for (int i = 0; i < s.steps.size(); ++i) {
            const Step &step = s.steps.at(i);
            if (step.kind == StepKind::SwapSeats && step.connectionId == id)
                steps.append(QString::number(i + 1));
        }
        if (!steps.isEmpty())
            result.append(QStringLiteral("「%1」第 %2 步")
                              .arg(s.name, steps.join(QStringLiteral("、"))));
    }
    return result;
}

bool PlainSeatStore::connectionReferencedByOtherSolutions(const QString &id) const {
    for (const Solution &s : solutions()) {
        if (s.id == m_solution.id)
            continue;
        for (const Step &step : s.steps) {
            if (step.kind == StepKind::SwapSeats && step.connectionId == id)
                return true;
        }
    }
    return false;
}

bool PlainSeatStore::executeWeek(int targetWeek, QString *error, QStringList *warnings) {
    const QList<WeekBlock> blocks = weekBlocks();
    WeekBlock block;
    bool found = false;
    for (const WeekBlock &b : blocks) {
        if (b.week == targetWeek) {
            block = b;
            found = true;
            break;
        }
    }
    if (!found) {
        if (error)
            *error = QStringLiteral("没有第 %1 周").arg(targetWeek);
        return false;
    }

    plainseat::engine::Context ctx;
    buildContext(&ctx);

    // 起点：从头按当前方案重算到上一周结束，避免方案/布局改动后沿用旧的运行历史。
    // pendingError 继承此前未清除的错误；若本周内被组合法清除且周末无残留，则本周可用。
    QString pendingError;
    RuntimeState temp = stateUpToStep(block.startStep - 1, &ctx, warnings, &pendingError);

    // 容错执行：本周中途的失败可被后续组合法修正；只看周末是否仍有未清除错误。
    for (int i = block.startStep; i <= block.endStep && i < m_solution.steps.size(); ++i) {
        const Step &step = m_solution.steps.at(i);
        if (step.kind == StepKind::StartWeek || step.temporary)
            continue;  // 临时层仅用于显示，不参与执行计算
        QString stepError;
        if (!plainseat::engine::applyStep(step, ctx, &temp, warnings, &stepError)) {
            if (pendingError.isEmpty())
                pendingError = QStringLiteral("第 %1 步「%2」执行失败：%3")
                                   .arg(i + 1)
                                   .arg(stepKindName(step.kind), stepError);
            continue;
        }
        // 组合法成功套用完整布局，清除本周此前的错误。
        if (step.kind == StepKind::SwitchLayout)
            pendingError.clear();
    }
    if (!pendingError.isEmpty()) {
        if (error)
            *error = pendingError;
        return false;
    }

    m_state = temp;
    m_currentWeek = targetWeek;
    m_cursorStepId = m_solution.steps.value(block.endStep).id;
    // 临时层只叠加显示，不进入上面对本周的计算。
    applyTemporaryOverlay();
    return true;
}

bool PlainSeatStore::executeNextWeek(QString *error) {
    const QList<WeekBlock> blocks = weekBlocks();
    if (blocks.isEmpty()) {
        if (error)
            *error = QStringLiteral("方案中没有任何「开启下一周」");
        return false;
    }
    int target = m_currentWeek + 1;
    if (target >= blocks.size()) {
        if (m_solution.loop)
            target = 0;
        else {
            if (error)
                *error = QStringLiteral("已是最后一周");
            return false;
        }
    }
    QStringList warnings;
    if (!executeWeek(target, error, &warnings))
        return false;
    sanitizeSeats();
    commitState();
    return true;
}

bool PlainSeatStore::executePrevWeek(QString *error) {
    if (m_currentWeek < 0) {
        if (error)
            *error = QStringLiteral("已经在最开始");
        return false;
    }
    if (m_currentWeek == 0) {
        m_state = initialState();
        m_currentWeek = -1;
        m_cursorStepId.clear();
        sanitizeSeats();
        commitState();
        return true;
    }

    // 回退同样按当前方案重算，保证与「下一周」/预览一致。
    const QList<WeekBlock> blocks = weekBlocks();
    const int prev = m_currentWeek - 1;
    int endStep = -1;
    for (const WeekBlock &b : blocks) {
        if (b.week == prev) {
            endStep = b.endStep;
            break;
        }
    }
    if (endStep < 0) {
        if (error)
            *error = QStringLiteral("没有可回退的历史记录");
        return false;
    }
    plainseat::engine::Context ctx;
    buildContext(&ctx);
    QStringList warnings;
    m_state = stateUpToStep(endStep, &ctx, &warnings);
    m_currentWeek = prev;
    m_cursorStepId = m_solution.steps.value(endStep).id;
    applyTemporaryOverlay();
    sanitizeSeats();
    commitState();
    return true;
}

bool PlainSeatStore::goToWeek(int week, QString *error) {
    const QList<WeekBlock> blocks = weekBlocks();
    if (week < 0) {
        resetRuntime();
        return true;
    }
    if (week >= blocks.size()) {
        if (error)
            *error = QStringLiteral("没有第 %1 周").arg(week + 1);
        return false;
    }
    plainseat::engine::Context ctx;
    buildContext(&ctx);
    QStringList warnings;
    const int endStep = blocks.at(week).endStep;
    m_state = stateUpToStep(endStep, &ctx, &warnings);
    m_currentWeek = week;
    m_cursorStepId = m_solution.steps.value(endStep).id;
    applyTemporaryOverlay();
    sanitizeSeats();
    commitState();
    return true;
}

void PlainSeatStore::resetRuntime() {
    m_state = initialState();
    m_currentWeek = -1;
    m_cursorStepId.clear();
    applyTemporaryOverlay();
    sanitizeSeats();
    commitState();
}

StepPreview PlainSeatStore::previewAtStep(int index) const {
    StepPreview preview;
    if (index < 0 || index >= m_solution.steps.size())
        return preview;

    // preview uses a non-const copy of context caches.
    QHash<QString, QStringList> cache;
    for (const Group &g : m_groups)
        cache.insert(g.id, membersOf(g.id));
    plainseat::engine::Context ctx;
    ctx.layouts = &m_layouts;
    ctx.fullLayouts = &m_fullLayouts;
    ctx.connections = &m_connections;
    ctx.groupMembers = &cache;

    // 从初始排布按当前方案顺序推算，避免使用可能过期的运行历史。
    const RuntimeState state = stateUpToStep(index, &ctx, &preview.warnings);

    preview.layoutId = state.layoutId;
    preview.assignment = state.assignment;
    preview.seats = state.seats;
    if (m_solution.steps.at(index).kind == StepKind::SwapSeats)
        preview.connectionId = m_solution.steps.at(index).connectionId;
    return preview;
}

// ---- 结构编辑 ----

bool PlainSeatStore::removeSlotAt(const QString &layoutId, int slotIndex) {
    ClassroomLayout *layout = classroomLayout(layoutId);
    if (!layout || slotIndex < 0 || slotIndex >= layout->positions.size())
        return false;
    layout->positions.removeAt(slotIndex);

    // 修正所有连线边：被删除的边移除，较大序号递减。
    for (ConnectionRecord &connection : m_connections) {
        for (int i = connection.edges.size() - 1; i >= 0; --i) {
            Edge &e = connection.edges[i];
            bool remove = false;
            if (connection.fromLayoutId == layoutId) {
                if (e.from == slotIndex)
                    remove = true;
                else if (e.from > slotIndex)
                    --e.from;
            }
            if (connection.toLayoutId == layoutId) {
                if (e.to == slotIndex)
                    remove = true;
                else if (e.to > slotIndex)
                    --e.to;
            }
            if (remove)
                connection.edges.removeAt(i);
        }
    }
    if (m_state.layoutId == layoutId) {
        reconcileAssignment();
        sanitizeSeats();
    }
    commitClassroomLayouts();
    commitConnections();
    emit assignmentChanged();
    return true;
}
