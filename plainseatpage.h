/**
 * @file plainseatpage.h
 * @brief PlainSeat 页面宿主：Sortition 风格左侧边栏 + 页面堆栈。
 *
 * 侧边栏项：主界面（座位展示）、换座方案（函数式换座）、名单、小组；底部：设置。
 * 由 PlainSeatPlugin 注册进 Suite 外壳的标签页。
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
#ifndef PLAINSEATPAGE_H
#define PLAINSEATPAGE_H

#include <QWidget>

class PlainSeatStore;
class FunctionPage;
class QStackedWidget;

namespace we::config {
class WConfig;
class WConfigTemplate;
} // namespace we::config

class PlainSeatPage : public QWidget {
    Q_OBJECT
public:
    explicit PlainSeatPage(const QString &dataDir, QWidget *parent = nullptr);
    ~PlainSeatPage() override;

    PlainSeatStore *store() const { return m_store; }

private:
    QWidget *buildSettingsPage();

    PlainSeatStore *m_store = nullptr;
    QStackedWidget *m_stack = nullptr;
    FunctionPage *m_functionPage = nullptr;
    we::config::WConfigTemplate *m_settingsTemplate = nullptr;
    we::config::WConfig *m_settingsConfig = nullptr;
};

#endif // PLAINSEATPAGE_H
