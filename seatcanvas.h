/**
 * @file seatcanvas.h
 * @brief PlainSeat 通用画布：绘制/编辑桌位，支持拖动与「连线」编辑换座方案。
 *
 * 四种模式：
 *  - GroupLayoutEdit：编辑一个小组布局模板（在网格上加/移/删桌子，选择后可转朝向）。
 *  - ClassroomEdit  ：编辑一套教室布局（拖动每个小组的中心位置）。
 *  - SeatView       ：只读查看当前排布（在活动布局上按位点绘制各组），用于组合法预览。
 *  - ConnectionEdit ：编辑一条连线记录——只显示其「起始布局」与「目标布局」
 *                     两层位点（两色、错开绘制保证重合位置都可点到），从当前层位点
 *                     连到下一层位点，形成跨层置换。
 *
 * 所有绘制都在「文档坐标」（doc）下完成，再经 m_view(scale+offset) 映射到控件像素，
 * 因此教室坐标可自适应缩放，鼠标命中测试用逆变换回到 doc 坐标。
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
#ifndef SEATCANVAS_H
#define SEATCANVAS_H

#include <QHash>
#include <QSet>
#include <QTransform>
#include <QWidget>
#include <QStringList>

/// 从「未分组人员」列表拖到画布时使用的自定义 MIME 类型（值为人员 id）。
inline constexpr const char *kPersonMimeType = "application/x-plainseat-person";

class PlainSeatStore;

namespace plainseat {
struct Group;
struct GroupLayout;
struct Slot;
} // namespace plainseat

class SeatCanvas : public QWidget {
    Q_OBJECT
public:
    enum Mode { GroupLayoutEdit, ClassroomEdit, SeatView, ConnectionEdit };

    explicit SeatCanvas(PlainSeatStore *store, QWidget *parent = nullptr);

    void setMode(Mode mode);
    void setGroupLayoutId(const QString &id);
    void setClassroomLayoutId(const QString &id);
    /// 连线编辑模式下当前编辑的连线记录 id。
    void setConnectionId(const QString &id);
    void reload();
    /// 预览某一周的排布：只覆盖绘制，不改动存储。
    void setPreview(const QString &layoutId, const QHash<QString, QString> &assignment,
                    const QHash<QString, QStringList> &seats);
    /// 预览是否允许拖动编辑（组合法在非当前周也能编辑）。
    void setPreviewEditable(bool editable);
    void clearPreview();
    bool hasPreview() const { return m_hasPreview; }

    /// 教室布局编辑：是否显示网格（格边长 = 桌子大小），并把位点吸附到格点。
    void setGridEnabled(bool enabled);
    bool gridEnabled() const { return m_gridEnabled; }

    int selectedDeskIndex() const { return m_selectedDesk; }
    int selectedSlotIndex() const { return m_selectedSlot; }


signals:
    void layoutEdited();    ///< 小组布局被编辑
    void classroomEdited(); ///< 教室布局被编辑
    void connectionEdited(); ///< 连线记录被编辑
    /// 展示态：把一个小组从 fromSlot 拖到 toSlot（交换两处的小组位置）。
    void groupSwapRequested(int fromSlot, int toSlot);
    /// 展示态：把成员拖到另一个位置/桌位（由页面确认跨组后可改归属）。
    void memberDropRequested(const QString &personId, int fromSlot, int fromDesk,
                             int toSlot, int toDesk);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    // 文档坐标 <-> 控件像素
    void rebuildView();
    QPointF toDoc(const QPointF &widgetPos) const;
    QPointF toWidget(const QPointF &docPos) const;

    // 命中测试
    int deskCellAt(const QPointF &doc) const;   ///< 小组布局网格单元索引；-1 = 无
    int deskIndexAt(const QPointF &doc) const;  ///< 命中已有桌子；-1 = 无
    int slotIndexAt(const QPointF &doc) const;   ///< 命中小组位置；-1 = 无
    /// 命中某位置里的第几张桌子（不论是否有人）；-1 = 没点到桌子。
    int deskIndexAt(const QPointF &doc, int slotIndex) const;
    /// 某位置各桌位的成员 id（空字符串 = 空桌）。
    QStringList seatsAt(int slotIndex) const;
    /// 把控件文档坐标变换到「位置内」的局部坐标（已计入位置朝向）。
    QPointF groupLocalPoint(const QPointF &doc, int slotIndex) const;
    int connectionEdgeIndexAt(const QPointF &doc) const; ///< 命中连线跨层箭线；-1 = 无

    // 绘制
    void paintGroupLayoutEdit(QPainter &p);
    void paintClassroom(QPainter &p);
    void paintConnectionEdit(QPainter &p);
    void drawGroupAt(QPainter &p, const QString &slotId, const QString &groupId,
                     const QPointF &center, double cell, int slotRot, int slotIndex,
                     bool highlight) const;

    // 连线编辑：两层位点的绘制中心（含错开偏移）。
    QPointF methodNodeCenter(const QPointF &slotPos, bool isFromLayer) const;
    /// 命中连线编辑的某个位点；返回 false = 未命中。
    bool methodNodeAt(const QPointF &doc, bool &isFromLayer, int &index) const;

    QSizeF groupDocSize(const QString &groupId, double cell) const;

    /// 当前用于绘制的「位置 → 小组」：预览优先。
    QHash<QString, QString> effectiveAssignment() const;
    /// 某位置的各桌位成员：预览时按预览排布现算。
    QStringList seatsForSlotId(const QString &slotId) const;

    PlainSeatStore *m_store = nullptr;
    Mode m_mode = GroupLayoutEdit;
    QString m_groupLayoutId;
    QString m_classroomId;
    QString m_connectionId;

    bool m_hasPreview = false;
    bool m_previewEditable = false;
    bool m_gridEnabled = false; ///< 教室布局编辑：网格（格边长 = 桌子大小）与格点吸附
    QHash<QString, QString> m_previewAssignment;
    QHash<QString, QStringList> m_previewSeats;

    QTransform m_view;
    int m_selectedDesk = -1;
    int m_selectedSlot = -1;

    // 交互状态
    bool m_dragging = false;
    int m_dragSlotIndex = -1;    ///< 正在拖动的位点序号
    bool m_linking = false;      ///< 正在连线
    int m_linkFromIndex = -1;    ///< 连线的起始位点序号
    QPointF m_linkCursorDoc;
    QPointF m_linkStartDoc;      ///< 连线按下时的位置（用于区分「单击标记」与「拖动连线」）

    // 教室布局：框选多选 + 整体平移
    bool m_boxSelecting = false;      ///< 正在框选
    QPointF m_boxStartDoc;            ///< 框选起点（文档坐标）
    QRectF m_boxDoc;                  ///< 当前框选矩形（文档坐标）
    QSet<int> m_selectedSlots;        ///< 已选中的位点序号
    QPointF m_dragPressDoc;           ///< 整体平移按下时的文档坐标
    QPointF m_dragAnchorPos;          ///< 主位点按下时的位置（用于网格吸附）
    QList<int> m_dragIndices;         ///< 参与整体平移的位点序号
    QList<QPointF> m_dragStartPositions; ///< 与 m_dragIndices 对应的按下时坐标

    // 展示态拖拽：小组换位 / 成员换组。
    bool m_draggingGroup = false;
    QString m_dragPersonId;      ///< 正在拖动的成员（空 = 未拖成员）
    int m_dragFromDesk = -1;     ///< 成员拖拽的起始桌位
    int m_dragTargetSlot = -1;   ///< 拖拽目标位置序号（高亮用）
    int m_dragTargetDesk = -1;   ///< 拖拽目标桌位
};

#endif // SEATCANVAS_H
