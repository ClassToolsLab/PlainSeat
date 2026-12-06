/**
 * @file rosterpage.h
 * @brief 人员名单页：批量录入 / 表格维护 / 所属分组。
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
#ifndef ROSTERPAGE_H
#define ROSTERPAGE_H

#include <QWidget>

class PlainSeatStore;
class QPlainTextEdit;
class QLabel;
class QTableWidget;
class QTimer;

class RosterPage : public QWidget {
    Q_OBJECT
public:
    explicit RosterPage(PlainSeatStore *store, QWidget *parent = nullptr);

public slots:
    void refresh();

private slots:
    void onParse();
    void onAddRow();
    void onRemoveRow();
    void onClear();
    void onSave();
    void commitFromTable();
    void onImportFromSharedRoster();
    void onExportToSharedRoster();

private:
    void scheduleCommit();

    PlainSeatStore *m_store = nullptr;
    QPlainTextEdit *m_input = nullptr;
    QTableWidget *m_table = nullptr;
    QTimer *m_commitTimer = nullptr; ///< 表格编辑防抖提交（避免每次按键都落盘）
    QLabel *m_saveLabel = nullptr;   ///< 「已保存：时间」，替代保存按钮
    bool m_loading = false;
};

#endif // ROSTERPAGE_H
