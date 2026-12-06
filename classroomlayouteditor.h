/**
 * @file classroomlayouteditor.h
 * @brief 教室布局编辑控件：只编辑教室布局（图层/位点），小组布局模板由「布局与名单」负责。
 *
 * 本控件只提供控制面板，画布由宿主提供并放在座位画布的同一位置，因此切换
 * 「布局编辑」模式时看起来就像在原画布上直接进入编辑。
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
#ifndef CLASSROOMLAYOUTEDITOR_H
#define CLASSROOMLAYOUTEDITOR_H

#include <QWidget>

class PlainSeatStore;
class SeatCanvas;
class QCheckBox;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;

class ClassroomLayoutEditor : public QWidget {
    Q_OBJECT
public:
    explicit ClassroomLayoutEditor(PlainSeatStore *store, SeatCanvas *canvas,
                                   QWidget *parent = nullptr);

    /// 让编辑器指向某条教室布局记录（用于右侧面板按步骤切换编辑器）。
    void setClassroomId(const QString &id);

public slots:
    void refresh();

private:
    QString currentClassroomId() const;
    void selectClassroomRow(const QString &id);
    void onClassroomRowChanged();
    void onRename();
    void onAdd();
    void onRemove();
    void onRowsMoved();
    void onClassroomSizeChanged();
    void onAddSlot();
    void onRemoveSlot();
    void onSave();

    PlainSeatStore *m_store = nullptr;
    SeatCanvas *m_canvas = nullptr;
    QListWidget *m_list = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QSpinBox *m_widthSpin = nullptr;
    QSpinBox *m_heightSpin = nullptr;
    QCheckBox *m_gridCheck = nullptr;
    bool m_loading = false;
};

#endif // CLASSROOMLAYOUTEDITOR_H
