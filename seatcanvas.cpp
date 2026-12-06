/**
 * @file seatcanvas.cpp
 * @brief SeatCanvas 实现。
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
#include "seatcanvas.h"

#include "plainseatstore.h"

#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

#include <QFont>
#include <QFontMetrics>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>

using namespace plainseat;

namespace {
constexpr double kCell = 64.0;    // 小组布局编辑网格单元
constexpr int kGridCols = 8;
constexpr int kGridRows = 6;
constexpr double kDeskGap = 1.5;  // 桌内边距（尽量小，让座位更大）
constexpr double kMargin = 5.0;

// 换座法：两层位点的绘制半径、命中半径与「下一布局」的错开偏移。
constexpr double kMethodNodeR = 16.0;
constexpr double kMethodHitRadius = 24.0;
constexpr double kMethodLayerOffset = 22.0;

/// 单元内的一张桌子矩形（rot 0=横放，90=竖放）。
QRectF deskRect(double cellX, double cellY, int rot, double cell) {
    const QRectF cellRect(cellX, cellY, cell, cell);
    const QRectF inner = cellRect.adjusted(kDeskGap, kDeskGap, -kDeskGap, -kDeskGap);
    if (rot == 90) {
        const double w = inner.height() * 0.86;
        return QRectF(inner.center().x() - w / 2.0, inner.y(), w, inner.height());
    }
    const double h = inner.width() * 0.86;
    return QRectF(inner.x(), inner.center().y() - h / 2.0, inner.width(), h);
}

/// 点到线段距离。
qreal distToSegment(const QPointF &p, const QPointF &a, const QPointF &b) {
    const QLineF ab(a, b);
    const qreal len2 = QLineF(a, b).length();
    if (len2 <= 1e-6)
        return QLineF(p, a).length();
    const QPointF abv = b - a;
    qreal t = QPointF::dotProduct(p - a, abv) / QPointF::dotProduct(abv, abv);
    t = qBound(0.0, t, 1.0);
    return QLineF(p, a + abv * t).length();
}
} // namespace

SeatCanvas::SeatCanvas(PlainSeatStore *store, QWidget *parent)
    : QWidget(parent), m_store(store) {
    setAutoFillBackground(true);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAcceptDrops(true);
}

void SeatCanvas::setMode(Mode mode) {
    m_mode = mode;
    m_selectedDesk = -1;
    m_selectedSlot = -1;
    m_selectedSlots.clear();
    m_boxSelecting = false;
    m_boxDoc = QRectF();
    m_dragging = false;
    m_linking = false;
    m_draggingGroup = false;
    m_dragPersonId.clear();
    m_dragFromDesk = -1;
    m_dragTargetSlot = -1;
    m_dragTargetDesk = -1;
    update();
}

void SeatCanvas::setGroupLayoutId(const QString &id) {
    m_groupLayoutId = id;
    m_selectedDesk = -1;
    update();
}

void SeatCanvas::setClassroomLayoutId(const QString &id) {
    m_classroomId = id;
    m_selectedSlot = -1;
    m_selectedSlots.clear();
    m_boxSelecting = false;
    m_boxDoc = QRectF();
    update();
}

void SeatCanvas::setConnectionId(const QString &id) {
    m_connectionId = id;
    m_linking = false;
    m_linkFromIndex = -1;
    update();
}

void SeatCanvas::reload() { update(); }

void SeatCanvas::setPreview(const QString &layoutId, const QHash<QString, QString> &assignment,
                            const QHash<QString, QStringList> &seats) {
    m_hasPreview = true;
    m_classroomId = layoutId;
    m_previewAssignment = assignment;
    m_previewSeats = seats;
    m_selectedSlot = -1;
    m_selectedSlots.clear();
    m_dragTargetSlot = -1;
    m_dragTargetDesk = -1;
    update();
}

void SeatCanvas::setPreviewEditable(bool editable) {
    m_previewEditable = editable;
    update();
}

void SeatCanvas::setGridEnabled(bool enabled) {
    if (m_gridEnabled == enabled)
        return;
    m_gridEnabled = enabled;
    update();
}

void SeatCanvas::clearPreview() {
    m_previewEditable = false;
    if (!m_hasPreview)
        return;
    m_hasPreview = false;
    m_previewAssignment.clear();
    m_previewSeats.clear();
    update();
}

QHash<QString, QString> SeatCanvas::effectiveAssignment() const {
    return m_hasPreview ? m_previewAssignment : m_store->assignment();
}

QStringList SeatCanvas::seatsForSlotId(const QString &slotId) const {
    if (!m_hasPreview)
        return m_store->seatsForSlot(slotId);
    if (m_previewSeats.contains(slotId))
        return m_previewSeats.value(slotId);
    const QString gid = m_previewAssignment.value(slotId);
    if (gid.isEmpty() || !m_store->group(gid))
        return {};
    QStringList ids;
    for (const Person &p : m_store->people()) {
        if (p.groupId == gid)
            ids << p.id;
    }
    return ids;
}

void SeatCanvas::rebuildView() {
    const QRectF r = rect();
    QRectF bounds(0, 0, 1200, 800);
    if (m_mode == GroupLayoutEdit) {
        bounds.setSize(QSizeF(kGridCols * kCell, kGridRows * kCell));
    } else if (m_mode == SeatView) {
        // 展示态按「实际有座位的范围」取景，边距压到最小，座位尽量大。
        QRectF content;
        bool first = true;
        for (const ClassroomLayout &c : m_store->classroomLayouts()) {
            const double half = c.deskSize * 1.6;
            for (const Slot &s : c.positions) {
                const QRectF box(s.x - half, s.y - half - c.deskSize * 0.5, half * 2.0,
                                 half * 2.0 + c.deskSize * 0.5);
                content = first ? box : content.united(box);
                first = false;
            }
        }
        if (!content.isEmpty())
            bounds = content;
    } else {
        // 所有教室布局共用同一取景范围：切换布局时座位大小保持一致。
        double docW = 0, docH = 0;
        for (const ClassroomLayout &c : m_store->classroomLayouts()) {
            docW = qMax(docW, c.width);
            docH = qMax(docH, c.height);
        }
        if (docW > 0)
            bounds.setWidth(docW);
        if (docH > 0)
            bounds.setHeight(docH);
    }

    const double s = qMin((r.width() - 2 * kMargin) / bounds.width(),
                          (r.height() - 2 * kMargin) / bounds.height());
    if (s <= 0)
        return;
    const double ox = (r.width() - bounds.width() * s) / 2.0 - bounds.left() * s;
    const double oy = (r.height() - bounds.height() * s) / 2.0 - bounds.top() * s;
    m_view = QTransform();
    m_view.translate(ox, oy);
    m_view.scale(s, s);
}

QPointF SeatCanvas::toDoc(const QPointF &widgetPos) const {
    bool ok = false;
    const QTransform inv = m_view.inverted(&ok);
    return ok ? inv.map(widgetPos) : widgetPos;
}

QPointF SeatCanvas::toWidget(const QPointF &docPos) const {
    return m_view.map(docPos);
}

int SeatCanvas::deskCellAt(const QPointF &doc) const {
    const int col = int(qFloor(doc.x() / kCell));
    const int row = int(qFloor(doc.y() / kCell));
    if (col < 0 || col >= kGridCols || row < 0 || row >= kGridRows)
        return -1;
    return row * kGridCols + col;
}

int SeatCanvas::deskIndexAt(const QPointF &doc) const {
    const GroupLayout *gl = m_store->groupLayout(m_groupLayoutId);
    if (!gl)
        return -1;
    for (int i = 0; i < gl->desks.size(); ++i) {
        const Desk &d = gl->desks.at(i);
        if (deskRect(d.gx * kCell, d.gy * kCell, d.rot, kCell).contains(doc))
            return i;
    }
    return -1;
}

QSizeF SeatCanvas::groupDocSize(const QString &groupId, double cell) const {
    const Group *g = m_store->group(groupId);
    const GroupLayout *gl = g ? m_store->groupLayout(g->layoutId) : nullptr;
    if (!gl || gl->desks.isEmpty()) {
        // 未设置小组布局模板时，按成员数横排显示，避免座位不可见。
        const int count = groupId.isEmpty() ? 1 : qMax(1, m_store->membersOf(groupId).size());
        return QSizeF(cell * count, cell);
    }
    int maxX = 0, maxY = 0;
    for (const Desk &d : gl->desks) {
        maxX = qMax(maxX, d.gx);
        maxY = qMax(maxY, d.gy);
    }
    return QSizeF((maxX + 1) * cell, (maxY + 1) * cell);
}

int SeatCanvas::slotIndexAt(const QPointF &doc) const {
    const ClassroomLayout *cl = m_store->classroomLayout(m_classroomId);
    if (!cl)
        return -1;
    for (int i = 0; i < cl->positions.size(); ++i) {
        const Slot &s = cl->positions.at(i);
        double radius;
        if (m_mode == ClassroomEdit) {
            radius = 20.0; // 编辑态只有圆点位点，用固定命中半径
        } else {
            const QString gid = effectiveAssignment().value(s.id);
            const QSizeF sz = groupDocSize(gid, cl->deskSize);
            radius = qMax(sz.width(), sz.height()) / 2.0 + 10.0;
        }
        if (QLineF(doc, QPointF(s.x, s.y)).length() <= radius)
            return i;
    }
    return -1;
}

QPointF SeatCanvas::groupLocalPoint(const QPointF &doc, int slotIndex) const {
    const ClassroomLayout *cl = m_store->classroomLayout(m_classroomId);
    if (!cl || slotIndex < 0 || slotIndex >= cl->positions.size())
        return doc;
    const Slot &s = cl->positions.at(slotIndex);
    const QString gid = effectiveAssignment().value(s.id);
    const QSizeF sz = groupDocSize(gid, cl->deskSize);
    QTransform t;
    t.translate(s.x, s.y);
    if (s.rot != 0)
        t.rotate(s.rot);
    t.translate(-sz.width() / 2.0, -sz.height() / 2.0);
    return t.inverted().map(doc);
}

QStringList SeatCanvas::seatsAt(int slotIndex) const {
    const ClassroomLayout *cl = m_store->classroomLayout(m_classroomId);
    if (!cl || slotIndex < 0 || slotIndex >= cl->positions.size())
        return {};
    return seatsForSlotId(cl->positions.at(slotIndex).id);
}

int SeatCanvas::deskIndexAt(const QPointF &doc, int slotIndex) const {
    if (m_mode != SeatView)
        return -1;
    const ClassroomLayout *cl = m_store->classroomLayout(m_classroomId);
    if (!cl || slotIndex < 0 || slotIndex >= cl->positions.size())
        return -1;
    const QString gid = effectiveAssignment().value(cl->positions.at(slotIndex).id);
    const Group *g = gid.isEmpty() ? nullptr : m_store->group(gid);
    const GroupLayout *gl = g ? m_store->groupLayout(g->layoutId) : nullptr;

    // 没有小组布局模板时与绘制保持一致：按成员数横排，保证仍能拖动人员。
    QList<Desk> desks;
    if (gl && !gl->desks.isEmpty()) {
        desks = gl->desks;
    } else {
        const int count = gid.isEmpty() ? 1 : qMax(1, m_store->membersOf(gid).size());
        for (int i = 0; i < count; ++i)
            desks.append(Desk{i, 0, 0});
    }

    const QPointF local = groupLocalPoint(doc, slotIndex);
    const double cell = cl->deskSize;
    for (int i = 0; i < desks.size(); ++i) {
        const Desk &d = desks.at(i);
        if (deskRect(d.gx * cell, d.gy * cell, d.rot, cell).contains(local))
            return i;
    }
    return -1;
}

int SeatCanvas::connectionEdgeIndexAt(const QPointF &doc) const {
    const ConnectionRecord *connection = m_store->connection(m_connectionId);
    if (!connection)
        return -1;
    const ClassroomLayout *a = m_store->classroomLayout(connection->fromLayoutId);
    const ClassroomLayout *b = m_store->classroomLayout(connection->toLayoutId);
    if (!a || !b)
        return -1;
    for (int i = 0; i < connection->edges.size(); ++i) {
        const Edge &e = connection->edges.at(i);
        if (e.from < 0 || e.from >= a->positions.size() ||
            e.to < 0 || e.to >= b->positions.size())
            continue;
        const QPointF pa = methodNodeCenter(
            QPointF(a->positions.at(e.from).x, a->positions.at(e.from).y), true);
        const QPointF pb = methodNodeCenter(
            QPointF(b->positions.at(e.to).x, b->positions.at(e.to).y), false);
        if (distToSegment(doc, pa, pb) <= 10.0)
            return i;
    }
    return -1;
}

void SeatCanvas::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    rebuildView();
    if (m_mode == GroupLayoutEdit)
        paintGroupLayoutEdit(p);
    else if (m_mode == ConnectionEdit)
        paintConnectionEdit(p);
    else
        paintClassroom(p);
}

void SeatCanvas::paintGroupLayoutEdit(QPainter &p) {
    p.save();
    p.setTransform(m_view, false);

    const QRectF area(0, 0, kGridCols * kCell, kGridRows * kCell);
    p.setPen(QPen(QColor(0xE1, 0xE4, 0xE8), 1.0));
    p.setBrush(QColor(0xF8, 0xFA, 0xFC));
    p.drawRect(area);
    for (int c = 0; c <= kGridCols; ++c)
        p.drawLine(QPointF(c * kCell, 0), QPointF(c * kCell, area.height()));
    for (int r = 0; r <= kGridRows; ++r)
        p.drawLine(QPointF(0, r * kCell), QPointF(area.width(), r * kCell));

    const GroupLayout *gl = m_store->groupLayout(m_groupLayoutId);
    if (gl) {
        for (int i = 0; i < gl->desks.size(); ++i) {
            const Desk &d = gl->desks.at(i);
            const QRectF r = deskRect(d.gx * kCell, d.gy * kCell, d.rot, kCell);
            const bool sel = (i == m_selectedDesk);
            p.setPen(QPen(sel ? QColor(0x00, 0x78, 0xD4) : QColor(0xB8, 0xBE, 0xC6), sel ? 2.0 : 1.0));
            p.setBrush(QColor(0xFF, 0xFF, 0xFF));
            p.drawRoundedRect(r, 6, 6);
            p.setPen(QPen(QColor(0xB0, 0xB8, 0xC0), 1.0));
            p.drawLine(QPointF(r.left() + 4, r.center().y()),
                       QPointF(r.right() - 4, r.center().y()));
        }
    }

    p.setPen(QColor(0x8A, 0x90, 0x98));
    p.drawText(area.adjusted(6, 6, -6, -6), Qt::AlignTop | Qt::AlignLeft,
               QStringLiteral("左键空格加桌 / 拖动移动 / 右键删除"));
    p.restore();
}

void SeatCanvas::paintClassroom(QPainter &p) {
    p.save();
    p.setTransform(m_view, false);

    const ClassroomLayout *cl = m_store->classroomLayout(m_classroomId);
    if (!cl) {
        p.restore();
        return;
    }

    const QRectF area(0, 0, cl->width, cl->height);
    p.setPen(QPen(QColor(0xE1, 0xE4, 0xE8), 1.0));
    p.setBrush(QColor(0xF8, 0xFA, 0xFC));
    p.drawRect(area);

    if (m_mode == ClassroomEdit && m_gridEnabled && cl->deskSize > 0) {
        // 网格：一个格子正好一张桌子大小，位点只能落在格点上。
        const double step = cl->deskSize;
        p.setPen(QPen(QColor(0xDD, 0xE3, 0xEA), 1.0));
        for (double x = step; x < cl->width; x += step)
            p.drawLine(QPointF(x, 0), QPointF(x, cl->height));
        for (double y = step; y < cl->height; y += step)
            p.drawLine(QPointF(0, y), QPointF(cl->width, y));
    } else {
        p.setPen(QPen(QColor(0xEE, 0xF1, 0xF4), 1.0));
        for (double x = 100; x < cl->width; x += 100)
            p.drawLine(QPointF(x, 0), QPointF(x, cl->height));
        for (double y = 100; y < cl->height; y += 100)
            p.drawLine(QPointF(0, y), QPointF(cl->width, y));
    }

    if (m_mode == ClassroomEdit) {
        // 叠加显示所有教室布局的位点（「图层」参考）：当前布局用高亮圆点并标注
        // 序号，其它布局用灰色小点；编辑区只显示位点，不绘制小组。
        for (const ClassroomLayout &c : m_store->classroomLayouts()) {
            const bool active = (c.id == cl->id);
            for (int i = 0; i < c.positions.size(); ++i) {
                const Slot &s = c.positions.at(i);
                const QPointF ctr(s.x, s.y);
                if (!active) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(0xCE, 0xD4, 0xDC));
                    p.drawEllipse(ctr, 9, 9);
                    continue;
                }
                const bool sel = m_selectedSlots.contains(i);
                p.setPen(QPen(QColor(0x00, 0x78, 0xD4), sel ? 2.5 : 1.5));
                p.setBrush(sel ? QColor(0x00, 0x78, 0xD4) : QColor(0xB6, 0xD8, 0xF5));
                p.drawEllipse(ctr, 16, 16);
                QFont f = p.font();
                f.setPointSizeF(9.0);
                p.setFont(f);
                p.setPen(QColor(0x12, 0x3A, 0x5C));
                p.drawText(QRectF(ctr.x() - 16, ctr.y() - 16, 32, 32),
                           Qt::AlignCenter, QString::number(i + 1));
            }
        }
        // 框选矩形。
        if (m_boxSelecting && !m_boxDoc.isEmpty()) {
            p.setPen(QPen(QColor(0x00, 0x78, 0xD4), 1.5, Qt::DashLine));
            p.setBrush(QColor(0x00, 0x78, 0xD4, 24));
            p.drawRect(m_boxDoc);
        }
        p.restore();
        return;
    }

    const QHash<QString, QString> assign = effectiveAssignment();
    for (int i = 0; i < cl->positions.size(); ++i) {
        const Slot &s = cl->positions.at(i);
        const QString gid = assign.value(s.id);
        const bool sel = (i == m_selectedSlot) || (i == m_dragTargetSlot);
        if (gid.isEmpty()) {
            // 展示态把空位也画出来：空位可以多于人数。
            if (m_mode == SeatView) {
                const QSizeF sz = groupDocSize(QString(), cl->deskSize);
                const QRectF r(s.x - sz.width() / 2.0, s.y - sz.height() / 2.0,
                               sz.width(), sz.height());
                p.setPen(QPen(QColor(0xB6, 0xBE, 0xC9), 1.0, Qt::DashLine));
                // 显式给一个浅色底，避免空位被绘制成深色块。
                p.setBrush(sel ? QColor(0x00, 0x78, 0xD4, 36)
                               : QColor(0xF1, 0xF4, 0xF8));
                p.drawRoundedRect(r, 8, 8);
                QFont f = p.font();
                f.setPointSizeF(8.0);
                p.setFont(f);
                p.setPen(QColor(0x8A, 0x94, 0xA3));
                p.drawText(r, Qt::AlignCenter, QStringLiteral("空位"));
            }
            continue;
        }
        drawGroupAt(p, s.id, gid, QPointF(s.x, s.y), cl->deskSize, s.rot, i, sel);
    }

    p.restore();
}

void SeatCanvas::paintConnectionEdit(QPainter &p) {
    const ConnectionRecord *connection = m_store->connection(m_connectionId);
    if (!connection)
        return;
    const ClassroomLayout *a = m_store->classroomLayout(connection->fromLayoutId);
    const ClassroomLayout *b = m_store->classroomLayout(connection->toLayoutId);

    // 只显示「当前布局」与「下一布局」两层位点，不再显示其它布局。
    const double docW = qMax(a ? a->width : 1200.0, b ? b->width : 1200.0);
    const double docH = qMax(a ? a->height : 800.0, b ? b->height : 800.0);

    p.save();
    p.setTransform(m_view, false);

    const QRectF area(0, 0, docW, docH);
    p.setPen(QPen(QColor(0xE1, 0xE4, 0xE8), 1.0));
    p.setBrush(QColor(0xF8, 0xFA, 0xFC));
    p.drawRect(area);
    p.setPen(QPen(QColor(0xEE, 0xF1, 0xF4), 1.0));
    for (double x = 100; x < docW; x += 100)
        p.drawLine(QPointF(x, 0), QPointF(x, docH));
    for (double y = 100; y < docH; y += 100)
        p.drawLine(QPointF(0, y), QPointF(docW, y));

    // 两层位点：当前布局=蓝色（真坐标），下一布局=橙色（整体错开，保证重合也可点到）。
    const QColor fromColor(0x00, 0x78, 0xD4);
    const QColor toColor(0xE8, 0xA3, 0x3D);
    auto drawLayer = [&](const ClassroomLayout *layer, bool isFrom) {
        if (!layer)
            return;
        const QColor c = isFrom ? fromColor : toColor;
        for (int i = 0; i < layer->positions.size(); ++i) {
            const Slot &s = layer->positions.at(i);
            const QPointF ctr = methodNodeCenter(QPointF(s.x, s.y), isFrom);
            const bool sel = m_linking && isFrom && (i == m_linkFromIndex);
            p.setPen(QPen(c.darker(130), sel ? 2.5 : 1.5));
            p.setBrush(sel ? c : c.lighter(165));
            p.drawEllipse(ctr, kMethodNodeR, kMethodNodeR);
            QFont f = p.font();
            f.setPointSizeF(9.0);
            p.setFont(f);
            p.setPen(c.darker(160));
            p.drawText(QRectF(ctr.x() - kMethodNodeR, ctr.y() - kMethodNodeR,
                              2 * kMethodNodeR, 2 * kMethodNodeR),
                       Qt::AlignCenter, QString::number(i + 1));
        }
    };
    drawLayer(a, true);
    drawLayer(b, false);

    // 跨层箭头：从「当前布局」位点指向「下一布局」位点。
    auto centerOf = [&](bool isFrom, int idx, QPointF &out) -> bool {
        const ClassroomLayout *layer = isFrom ? a : b;
        if (!layer || idx < 0 || idx >= layer->positions.size())
            return false;
        const Slot &s = layer->positions.at(idx);
        out = methodNodeCenter(QPointF(s.x, s.y), isFrom);
        return true;
    };
    for (const Edge &e : connection->edges) {
        QPointF pa, pb;
        if (!centerOf(true, e.from, pa) || !centerOf(false, e.to, pb))
            continue;
        const QLineF line(pa, pb);
        const double len = line.length();
        if (len < 1e-6)
            continue;
        const QPointF dir = (pb - pa) / len;
        const QPointF p1 = pa + dir * (kMethodNodeR + 2.0);
        const QPointF p2 = pb - dir * (kMethodNodeR + 2.0);
        if (QLineF(p1, p2).length() < 1e-6)
            continue;
        p.setPen(QPen(QColor(0xD1, 0x3A, 0x2B), 2.0));
        p.drawLine(p1, p2);
        const QPointF perp(-dir.y(), dir.x());
        QPolygonF head;
        head << p2 << (p2 - dir * 12.0 + perp * 6.0) << (p2 - dir * 12.0 - perp * 6.0);
        p.setBrush(QColor(0xD1, 0x3A, 0x2B));
        p.drawPolygon(head);
    }

    // 正在连线的预览虚线。
    if (m_linking && m_linkFromIndex >= 0) {
        QPointF pa;
        if (centerOf(true, m_linkFromIndex, pa)) {
            p.setPen(QPen(QColor(0xD1, 0x3A, 0x2B), 2.0, Qt::DashLine));
            p.drawLine(pa, m_linkCursorDoc);
        }
    }

    p.restore();

    // 图例（控件坐标，清晰不缩放）。
    p.setPen(QColor(0x4A, 0x54, 0x62));
    p.drawText(QRect(12, 8, width() - 24, 20), Qt::AlignTop | Qt::AlignLeft,
               QStringLiteral("蓝=起始布局（%1）　橙=目标布局（%2）｜左键拖连线、右键删线")
                   .arg(a ? a->name : QStringLiteral("?"),
                        b ? b->name : QStringLiteral("?")));
}

QPointF SeatCanvas::methodNodeCenter(const QPointF &slotPos, bool isFromLayer) const {
    // 「下一布局」整体错开一个固定对角线偏移，保证与「当前布局」重合的位点都可点到。
    return isFromLayer ? slotPos : slotPos + QPointF(kMethodLayerOffset, kMethodLayerOffset);
}

bool SeatCanvas::methodNodeAt(const QPointF &doc, bool &isFromLayer, int &index) const {
    const ConnectionRecord *connection = m_store->connection(m_connectionId);
    if (!connection)
        return false;
    const ClassroomLayout *a = m_store->classroomLayout(connection->fromLayoutId);
    const ClassroomLayout *b = m_store->classroomLayout(connection->toLayoutId);

    double best = kMethodHitRadius;
    bool found = false;
    auto probe = [&](const ClassroomLayout *layer, bool isFrom) {
        if (!layer)
            return;
        for (int i = 0; i < layer->positions.size(); ++i) {
            const Slot &s = layer->positions.at(i);
            const QPointF ctr = methodNodeCenter(QPointF(s.x, s.y), isFrom);
            const double d = QLineF(doc, ctr).length();
            if (d <= best) {
                best = d;
                isFromLayer = isFrom;
                index = i;
                found = true;
            }
        }
    };
    // 先测「当前布局」再测「下一布局」；取最近者，两层错开后重合位置自然分离。
    probe(a, true);
    probe(b, false);
    return found;
}

void SeatCanvas::drawGroupAt(QPainter &p, const QString &slotId, const QString &gid,
                             const QPointF &center, double cell, int rot, int slotIndex,
                             bool highlight) const {
    const Group *g = m_store->group(gid);
    const GroupLayout *gl = g ? m_store->groupLayout(g->layoutId) : nullptr;
    QColor color(g ? g->color : QStringLiteral("#888888"));
    if (!color.isValid())
        color = QColor(0x88, 0x88, 0x88);

    const QSizeF sz = groupDocSize(gid, cell);
    p.save();
    p.translate(center);
    if (rot != 0)
        p.rotate(rot);
    p.translate(-sz.width() / 2.0, -sz.height() / 2.0);

    QColor bg = color;
    bg.setAlpha(highlight ? 70 : 36);
    p.setPen(QPen(color, highlight ? 2.0 : 1.0, Qt::DashLine));
    p.setBrush(bg);
    p.drawRoundedRect(QRectF(0, 0, sz.width(), sz.height()), 8, 8);

    const bool showMembers = (m_mode == SeatView);
    QStringList seats;
    if (showMembers && g)
        seats = seatsForSlotId(slotId);

    QList<Desk> fallbackDesks;
    if (!gl || gl->desks.isEmpty()) {
        const int count = gid.isEmpty() ? 1 : qMax(1, m_store->membersOf(gid).size());
        for (int i = 0; i < count; ++i)
            fallbackDesks.append(Desk{i, 0, 0});
    }
    const QList<Desk> &desks = (gl && !gl->desks.isEmpty()) ? gl->desks : fallbackDesks;
    {
        for (int i = 0; i < desks.size(); ++i) {
            const Desk &d = desks.at(i);
            const QRectF r = deskRect(d.gx * cell, d.gy * cell, d.rot, cell);
            // 只有「当前鼠标所在的这个位置」才画目标桌高亮，避免每组的同一桌位都被点亮。
            const bool dropTarget = showMembers && slotIndex == m_dragTargetSlot &&
                                    m_dragTargetDesk >= 0 && i == m_dragTargetDesk;
            p.setPen(QPen(dropTarget ? QColor(0x00, 0x78, 0xD4) : color.darker(115),
                          dropTarget ? 2.0 : 1.0));
            p.setBrush(dropTarget ? QColor(0x00, 0x78, 0xD4, 40) : QColor(0xFF, 0xFF, 0xFF));
            p.drawRoundedRect(r, 5, 5);
            // 展示态：把成员按桌位顺序写进桌子，空桌保持空白（空位可多于人数）。
            if (showMembers && i < seats.size() && !seats.at(i).isEmpty()) {
                QString name;
                for (const Person &person : m_store->people())
                    if (person.id == seats.at(i)) {
                        name = person.name;
                        break;
                    }
                QFont f = p.font();
                f.setPointSizeF(qMax(6.0, cell * 0.18));
                p.setFont(f);
                const QFontMetrics fm(f);
                const QString text =
                    fm.elidedText(name, Qt::ElideRight, int(r.width()) - 4);
                p.setPen(QColor(0x33, 0x3A, 0x45));
                p.drawText(r, Qt::AlignCenter, text);
            }
        }
    }

    if (g) {
        QFont f = p.font();
        f.setPointSizeF(qMax(7.0, cell * 0.22));
        p.setFont(f);
        p.setPen(color.darker(140));
        if (showMembers) {
            // 展示态把组名放到组框上沿，避免压住桌位里的成员名。
            p.drawText(QRectF(0, -cell * 0.42, sz.width(), cell * 0.36),
                       Qt::AlignCenter, g->name);
        } else {
            p.drawText(QRectF(0, 0, sz.width(), sz.height()), Qt::AlignCenter, g->name);
        }
    }
    p.restore();
}

void SeatCanvas::mouseDoubleClickEvent(QMouseEvent *event) {
    // 小组布局编辑：双击桌子直接切换横/竖朝向。
    if (m_mode == GroupLayoutEdit) {
        GroupLayout *gl = m_store->groupLayout(m_groupLayoutId);
        if (gl) {
            const int di = deskIndexAt(toDoc(event->position()));
            if (di >= 0) {
                gl->desks[di].rot = (gl->desks[di].rot == 90) ? 0 : 90;
                m_selectedDesk = di;
                update();
                emit layoutEdited();
                return;
            }
        }
    }
    QWidget::mouseDoubleClickEvent(event);
}

void SeatCanvas::mousePressEvent(QMouseEvent *event) {
    // 预览态默认只读；组合法在非当前周也允许编辑时，可正常拖动改位。
    if (m_hasPreview && !m_previewEditable) {
        QWidget::mousePressEvent(event);
        return;
    }
    const QPointF doc = toDoc(event->position());

    if (m_mode == GroupLayoutEdit) {
        GroupLayout *gl = m_store->groupLayout(m_groupLayoutId);
        if (!gl)
            return;
        const int di = deskIndexAt(doc);
        if (event->button() == Qt::RightButton) {
            if (di >= 0) {
                gl->desks.removeAt(di);
                m_selectedDesk = -1;
                update();
                emit layoutEdited();
            }
            return;
        }
        if (di >= 0) {
            m_selectedDesk = di;
            m_dragging = true;
        } else {
            const int idx = deskCellAt(doc);
            if (idx >= 0) {
                const int col = idx % kGridCols;
                const int row = idx / kGridCols;
                bool occupied = false;
                for (const Desk &d : gl->desks)
                    if (d.gx == col && d.gy == row)
                        occupied = true;
                if (!occupied) {
                    gl->desks.append({col, row, 0});
                    m_selectedDesk = gl->desks.size() - 1;
                    emit layoutEdited();
                }
            }
        }
        update();
        return;
    }

    if (m_mode == ClassroomEdit) {
        ClassroomLayout *cl = m_store->classroomLayout(m_classroomId);
        if (!cl) {
            update();
            return;
        }
        const int si = slotIndexAt(doc);
        if (event->button() != Qt::LeftButton) {
            m_selectedSlot = si;
            update();
            return;
        }
        const bool add = (event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier)) != 0;
        if (si >= 0) {
            if (add) {
                // Ctrl/Shift：加选或取消选择（不开始拖动）。
                if (m_selectedSlots.contains(si)) {
                    m_selectedSlots.remove(si);
                    m_selectedSlot = m_selectedSlots.isEmpty() ? -1 : *m_selectedSlots.begin();
                    update();
                    return;
                }
                m_selectedSlots.insert(si);
            } else if (!m_selectedSlots.contains(si)) {
                m_selectedSlots.clear();
                m_selectedSlots.insert(si);
            }
            m_selectedSlot = si;
            // 整体平移：记录所有选中位点的按下位置。
            m_dragging = true;
            m_dragSlotIndex = si;
            m_dragPressDoc = doc;
            m_dragAnchorPos = QPointF(cl->positions.at(si).x, cl->positions.at(si).y);
            m_dragIndices.clear();
            m_dragStartPositions.clear();
            for (int idx : m_selectedSlots) {
                if (idx < 0 || idx >= cl->positions.size())
                    continue;
                m_dragIndices.append(idx);
                m_dragStartPositions.append(
                    QPointF(cl->positions.at(idx).x, cl->positions.at(idx).y));
            }
        } else {
            // 空白处按下：开始框选（未按 Ctrl/Shift 时先清空已有选择）。
            if (!add)
                m_selectedSlots.clear();
            m_selectedSlot = -1;
            m_boxSelecting = true;
            m_boxStartDoc = doc;
            m_boxDoc = QRectF();
        }
        update();
        return;
    }

    // SeatView：直接操作座位——拖成员换组、拖小组换位置。
    if (m_mode == SeatView) {
        const int si = slotIndexAt(doc);
        m_selectedSlot = si;
        if (si >= 0 && event->button() == Qt::LeftButton) {
            const int di = deskIndexAt(doc, si);
            const QStringList seats = seatsAt(si);
            const bool onPerson = di >= 0 && di < seats.size() && !seats.at(di).isEmpty();
            if (onPerson) {
                m_dragPersonId = seats.at(di);
                m_dragSlotIndex = si;
                m_dragFromDesk = di;
                m_dragTargetSlot = si;
                m_dragTargetDesk = di;
            } else {
                // 点在空桌或位点空白处：拖动整个小组换位置。
                const ClassroomLayout *cl = m_store->classroomLayout(m_classroomId);
                if (cl && si < cl->positions.size() &&
                    effectiveAssignment().contains(cl->positions.at(si).id)) {
                    m_draggingGroup = true;
                    m_dragSlotIndex = si;
                    m_dragFromDesk = -1;
                    m_dragTargetSlot = si;
                    m_dragTargetDesk = -1;
                }
            }
        }
        update();
        return;
    }

    // ConnectionEdit：左键从「起始布局」位点起拖，右键删除箭线。
    if (m_mode == ConnectionEdit) {
        ConnectionRecord *connection = m_store->connection(m_connectionId);
        if (event->button() == Qt::RightButton) {
            const int ei = connectionEdgeIndexAt(doc);
            if (connection && ei >= 0) {
                connection->edges.removeAt(ei);
                m_store->commitConnections();
                update();
                emit connectionEdited();
            }
            return;
        }
        bool isFrom = false;
        int idx = -1;
        if (methodNodeAt(doc, isFrom, idx) && isFrom) {
            m_linking = true;
            m_linkFromIndex = idx;
            m_linkCursorDoc = doc;
            m_linkStartDoc = doc;
            update();
        }
        return;
    }
}

void SeatCanvas::mouseMoveEvent(QMouseEvent *event) {
    const QPointF doc = toDoc(event->position());

    if (m_mode == GroupLayoutEdit && m_dragging && m_selectedDesk >= 0) {
        GroupLayout *gl = m_store->groupLayout(m_groupLayoutId);
        const int idx = deskCellAt(doc);
        if (gl && idx >= 0) {
            const int col = idx % kGridCols;
            const int row = idx / kGridCols;
            bool occupied = false;
            for (int i = 0; i < gl->desks.size(); ++i) {
                if (i == m_selectedDesk)
                    continue;
                if (gl->desks.at(i).gx == col && gl->desks.at(i).gy == row)
                    occupied = true;
            }
            if (!occupied && (gl->desks.at(m_selectedDesk).gx != col ||
                              gl->desks.at(m_selectedDesk).gy != row)) {
                gl->desks[m_selectedDesk].gx = col;
                gl->desks[m_selectedDesk].gy = row;
                update();
                emit layoutEdited();
            }
        }
        return;
    }

    if (m_mode == ClassroomEdit) {
        if (m_boxSelecting) {
            m_boxDoc = QRectF(m_boxStartDoc, doc).normalized();
            update();
            return;
        }
        if (m_dragging && m_dragSlotIndex >= 0) {
            ClassroomLayout *cl = m_store->classroomLayout(m_classroomId);
            if (cl && !m_dragIndices.isEmpty() &&
                m_dragIndices.size() == m_dragStartPositions.size()) {
                QPointF delta = doc - m_dragPressDoc;
                if (m_gridEnabled && cl->deskSize > 0) {
                    // 主位点吸附到格点，其余选中位点保持相对位置一起平移。
                    const double step = cl->deskSize;
                    delta = QPointF(qRound((m_dragAnchorPos.x() + delta.x()) / step) * step -
                                        m_dragAnchorPos.x(),
                                    qRound((m_dragAnchorPos.y() + delta.y()) / step) * step -
                                        m_dragAnchorPos.y());
                } else {
                    // 未启用网格时仍按 10px 吸附（主位点对齐，整体保持相对位置）。
                    delta = QPointF(qRound((m_dragAnchorPos.x() + delta.x()) / 10.0) * 10.0 -
                                        m_dragAnchorPos.x(),
                                    qRound((m_dragAnchorPos.y() + delta.y()) / 10.0) * 10.0 -
                                        m_dragAnchorPos.y());
                }
                // 整体平移不越出布局范围。
                double minX = 0, minY = 0, maxX = 0, maxY = 0;
                for (int i = 0; i < m_dragStartPositions.size(); ++i) {
                    const QPointF &p = m_dragStartPositions.at(i);
                    if (i == 0) {
                        minX = maxX = p.x();
                        minY = maxY = p.y();
                    } else {
                        minX = qMin(minX, p.x());
                        maxX = qMax(maxX, p.x());
                        minY = qMin(minY, p.y());
                        maxY = qMax(maxY, p.y());
                    }
                }
                delta.setX(qBound(-minX, delta.x(), qMax(-minX, cl->width - maxX)));
                delta.setY(qBound(-minY, delta.y(), qMax(-minY, cl->height - maxY)));

                bool changed = false;
                for (int i = 0; i < m_dragIndices.size(); ++i) {
                    const int idx = m_dragIndices.at(i);
                    if (idx < 0 || idx >= cl->positions.size())
                        continue;
                    Slot &s = cl->positions[idx];
                    const QPointF np = m_dragStartPositions.at(i) + delta;
                    if (s.x != np.x() || s.y != np.y()) {
                        s.x = np.x();
                        s.y = np.y();
                        changed = true;
                    }
                }
                if (changed) {
                    update();
                    emit classroomEdited();
                }
            }
            return;
        }
        return;
    }

    if (m_mode == SeatView && (m_draggingGroup || !m_dragPersonId.isEmpty())) {
        const int slot = slotIndexAt(doc);
        const int desk = (!m_dragPersonId.isEmpty() && slot >= 0) ? deskIndexAt(doc, slot) : -1;
        // 只有目标位置/桌位变化时才重绘，避免拖动过程中每帧全画布重绘导致卡顿。
        if (slot != m_dragTargetSlot || desk != m_dragTargetDesk) {
            m_dragTargetSlot = slot;
            m_dragTargetDesk = desk;
            update();
        }
        return;
    }

    if (m_mode == ConnectionEdit && m_linking) {
        m_linkCursorDoc = doc;
        update();
    }
}

void SeatCanvas::mouseReleaseEvent(QMouseEvent *event) {
    const QPointF doc = toDoc(event->position());

    // 教室布局：结束框选，把框内位点并入选择。
    if (m_mode == ClassroomEdit && m_boxSelecting) {
        m_boxSelecting = false;
        const ClassroomLayout *cl = m_store->classroomLayout(m_classroomId);
        if (cl && !m_boxDoc.isEmpty()) {
            for (int i = 0; i < cl->positions.size(); ++i) {
                const Slot &s = cl->positions.at(i);
                if (m_boxDoc.contains(QPointF(s.x, s.y)))
                    m_selectedSlots.insert(i);
            }
        }
        m_selectedSlot = m_selectedSlots.isEmpty() ? -1 : *m_selectedSlots.begin();
        m_boxDoc = QRectF();
        update();
        return;
    }

    // SeatView：松开时若落在另一个位置/桌位，请求交换小组或移动成员。
    if (m_mode == SeatView && (m_draggingGroup || !m_dragPersonId.isEmpty())) {
        const int from = m_dragSlotIndex;
        const int fromDesk = m_dragFromDesk;
        const int to = slotIndexAt(doc);
        const int toDesk = (to >= 0) ? deskIndexAt(doc, to) : -1;
        const bool wasGroup = m_draggingGroup;
        const QString personId = m_dragPersonId;
        m_draggingGroup = false;
        m_dragPersonId.clear();
        m_dragFromDesk = -1;
        m_dragTargetSlot = -1;
        m_dragTargetDesk = -1;
        m_dragSlotIndex = -1;
        update();
        if (!personId.isEmpty()) {
            if (from >= 0 && to >= 0 && toDesk >= 0 &&
                (from != to || fromDesk != toDesk))
                emit memberDropRequested(personId, from, fromDesk, to, toDesk);
        } else if (wasGroup && from >= 0 && to >= 0 && from != to) {
            emit groupSwapRequested(from, to);
        }
        return;
    }

    if (m_mode == ConnectionEdit && m_linking) {
        m_linking = false;
        bool isFrom = false;
        int idx = -1;
        const bool hit = methodNodeAt(doc, isFrom, idx);
        ConnectionRecord *connection = m_store->connection(m_connectionId);
        if (connection && hit && !isFrom && m_linkFromIndex >= 0) {
            m_store->setConnectionEdge(connection->id, m_linkFromIndex, idx);
            emit connectionEdited();
        }
        m_linkFromIndex = -1;
        update();
    }

    m_dragging = false;
    m_dragSlotIndex = -1;
}

void SeatCanvas::dragEnterEvent(QDragEnterEvent *event) {
    if (m_mode == SeatView && (m_previewEditable || !m_hasPreview) &&
        event->mimeData()->hasFormat(kPersonMimeType))
        event->acceptProposedAction();
    else
        event->ignore();
}

void SeatCanvas::dragMoveEvent(QDragMoveEvent *event) {
    if (m_mode != SeatView || (m_hasPreview && !m_previewEditable) ||
        !event->mimeData()->hasFormat(kPersonMimeType)) {
        event->ignore();
        return;
    }
    const QPointF doc = toDoc(event->position());
    m_dragTargetSlot = slotIndexAt(doc);
    m_dragTargetDesk = m_dragTargetSlot >= 0 ? deskIndexAt(doc, m_dragTargetSlot) : -1;
    update();
    if (m_dragTargetSlot >= 0 && m_dragTargetDesk >= 0)
        event->acceptProposedAction();
    else
        event->ignore();
}

void SeatCanvas::dragLeaveEvent(QDragLeaveEvent *event) {
    m_dragTargetSlot = -1;
    m_dragTargetDesk = -1;
    update();
    QWidget::dragLeaveEvent(event);
}

void SeatCanvas::dropEvent(QDropEvent *event) {
    if (m_mode != SeatView || (m_hasPreview && !m_previewEditable) ||
        !event->mimeData()->hasFormat(kPersonMimeType)) {
        event->ignore();
        return;
    }
    const QString personId = QString::fromUtf8(event->mimeData()->data(kPersonMimeType));
    const QPointF doc = toDoc(event->position());
    const int slot = slotIndexAt(doc);
    const int desk = slot >= 0 ? deskIndexAt(doc, slot) : -1;
    m_dragTargetSlot = -1;
    m_dragTargetDesk = -1;
    update();
    if (slot < 0 || desk < 0 || personId.isEmpty()) {
        event->ignore();
        return;
    }
    event->acceptProposedAction();
    emit memberDropRequested(personId, -1, -1, slot, desk);
}
