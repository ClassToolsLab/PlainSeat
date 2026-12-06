/**
 * @file plainseatpage.cpp
 * @brief PlainSeat 页面宿主实现。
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
#include "plainseatpage.h"

#include "functionpage.h"
#include "layoutpage.h"
#include "layoutrosterpresenter.h"
#include "layoutrosterview.h"
#include "mainpage.h"
#include "plainseatstore.h"
#include "rosterpage.h"

#include "WECore/config/WConfig.h"
#include "WECore/config/WConfigItemInfo.h"
#include "WECore/config/WConfigTemplate.h"
#include "WECore/config/WConfigWidget.h"
#include "WECore/config/WCoreSettings.h"
#include "WECore/def/wedef.h"
#include "WECore/plugin/wplugin.h"
#include "WECore/plugin/wplugindata.h"
#include "WECore/style/wstyle.h"
#include "WECore/utils/navsidebar.h"

#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QStackedWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {

// 「关于」页内容：由设置模板中的容器型 display 项承载。
QWidget *buildAboutPanel(QWidget *parent) {
    auto *panel = new QWidget(parent);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    QString name = QStringLiteral("座位工具");
    QString desc = QStringLiteral("班级座位排布工具");
    QString version;
    QString author;
    QString homepage;
    if (PPlugin) {
        if (!PPlugin->name().isEmpty())
            name = PPlugin->name();
        if (!PPlugin->desc().isEmpty())
            desc = PPlugin->desc();
        version = PPlugin->version();
        author = PPlugin->author();
        homepage = PPlugin->getMetaData(
                       QString::fromLatin1(we::Consts::Plugin::Homepage))
                       .toString();
    }

    auto *title = new QLabel(name, panel);
    QFont titleFont = title->font();
    titleFont.setPointSize(titleFont.pointSize() + 4);
    titleFont.setBold(true);
    title->setFont(titleFont);

    auto *descLabel = new QLabel(desc, panel);
    descLabel->setWordWrap(true);
    descLabel->setVisible(!desc.isEmpty());

    QString meta = QStringLiteral("版本：%1")
                       .arg(version.isEmpty() ? QStringLiteral("-") : version);
    if (!author.isEmpty())
        meta += QStringLiteral("<br/>作者：%1").arg(author);
    if (!homepage.isEmpty())
        meta += QStringLiteral("<br/>主页：<a href=\"%1\">%1</a>").arg(homepage);
    auto *metaLabel = new QLabel(meta, panel);
    metaLabel->setWordWrap(true);
    metaLabel->setOpenExternalLinks(true);
    metaLabel->setTextInteractionFlags(Qt::TextBrowserInteraction);

    auto *license = new QLabel(
        QStringLiteral("本程序使用 GNU Lesser General Public License v3.0 发布。"),
        panel);
    license->setWordWrap(true);
    QFont licenseFont = license->font();
    licenseFont.setPointSize(licenseFont.pointSize() - 1);
    license->setFont(licenseFont);

    layout->addWidget(title);
    layout->addWidget(descLabel);
    layout->addWidget(metaLabel);
    layout->addWidget(license);
    layout->addStretch();
    return panel;
}

} // namespace

PlainSeatPage::PlainSeatPage(const QString &dataDir, QWidget *parent) : QWidget(parent) {
    m_store = new PlainSeatStore(dataDir, this);
    m_store->load();

    // 设置页模板：数据目录/数据文件用只读 label 项展示，操作按钮用 action 项
    // （点击即时执行，不依赖 WConfig 的保存）。
    m_settingsTemplate = new we::config::WConfigTemplate;
    m_settingsTemplate->addCustom(
        QString(), QStringLiteral("dataDir"),
        we::config::WConfigItemInfo()
            .defaultItem(QStringLiteral("label"))
            .displayName(QStringLiteral("数据目录"))
            .defaultValue(m_store->dataDir()));
    m_settingsTemplate->addCustom(
        QString(), QStringLiteral("dataFiles"),
        we::config::WConfigItemInfo()
            .defaultItem(QStringLiteral("label"))
            .displayName(QStringLiteral("数据文件"))
            .defaultValue(m_store->dataFiles().join(QStringLiteral(" / "))));
    m_settingsTemplate->addAction(
        QString(), QStringLiteral("save"),
        we::config::WConfigItemInfo()
            .displayName(QStringLiteral("保存数据"))
            .callback([this]() { m_store->save(); }));
    m_settingsTemplate->addAction(
        QString(), QStringLiteral("reload"),
        we::config::WConfigItemInfo()
            .displayName(QStringLiteral("重新载入"))
            .callback([this]() { m_store->load(); }));
    m_settingsTemplate->addAction(
        QString(), QStringLiteral("openDataDir"),
        we::config::WConfigItemInfo()
            .displayName(QStringLiteral("打开数据目录"))
            .callback([this]() {
                QDesktopServices::openUrl(QUrl::fromLocalFile(m_store->dataDir()));
            }));

    // 「关于」页：容器型 display 项，具体内容由设置控件填装。
    m_settingsTemplate->addCustom(QStringLiteral("About"),
                                  QStringLiteral("Content"),
                                  QStringLiteral("display"));
    m_settingsTemplate->setViewerMeta(QStringLiteral("About"),
                                      QStringLiteral("关于"),
                                      QStringLiteral("版本、作者与项目主页"));

    // 作为 Active main widget（独立应用）时，把 WECore 基础设置与样式模板
    // 一并构建进本页，设置页因此兼作独立的 WECore 设置入口。
    if (PPlugin &&
        (PPlugin->isActiveMainWidget() ||
         PPlugin->initArg() == QStringLiteral("start"))) {
        we::config::WCoreSettings::buildTemplate(*m_settingsTemplate);
        we::style::WStyle::buildTemplate(
            *m_settingsTemplate, QString::fromLatin1(we::Consts::Config::Style));
    }

    // 设置文件存于插件配置目录；未分配实例（configDir 为空）时退回数据目录。
    QDir configDir;
    if (PPlugin)
        configDir = PPlugin->configDir();
    if (configDir.path().isEmpty() || configDir.path() == QStringLiteral("."))
        configDir = QDir(m_store->dataDir());
    QDir().mkpath(configDir.absolutePath());

    m_settingsConfig = new we::config::WConfig(this);
    m_settingsConfig->initialize(
        configDir.filePath(QStringLiteral("settings.json")), m_settingsTemplate);

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *sidebar = new NavSideBar(this);
    sidebar->setExpandable(true);
    sidebar->setLogoText(QStringLiteral("座"));

    m_stack = new QStackedWidget(this);
    // 主界面：保留原有座位排布展示与周次执行。
    m_stack->addWidget(new MainPage(m_store, m_stack));
    // 换座方案：函数式换座的执行顺序、布局/连线编辑与属性。
    m_functionPage = new FunctionPage(m_store, m_stack);
    m_stack->addWidget(m_functionPage);
    // 名单：录入与表格维护；小组：小组、小组布局与成员分配。
    m_stack->addWidget(new RosterPage(m_store, m_stack));
    m_stack->addWidget(new LayoutRosterView(new LayoutRosterPresenter(m_store, this), m_stack));
    // 布局：位置布局（仅位点）与小组布局（桌子模板）的集中编辑页。
    m_stack->addWidget(new LayoutPage(m_store, m_stack));
    m_stack->addWidget(buildSettingsPage());

    sidebar->addNavItem(QStringLiteral(":/plainseat/icons/home.svg"),
                        QStringLiteral("主界面"));
    sidebar->addNavItem(QStringLiteral(":/plainseat/icons/swap.svg"),
                        QStringLiteral("换座方案"));
    sidebar->addNavItem(QStringLiteral(":/plainseat/icons/roster.svg"),
                        QStringLiteral("名单"));
    sidebar->addNavItem(QStringLiteral(":/plainseat/icons/group.svg"),
                        QStringLiteral("小组"));
    sidebar->addNavItem(QStringLiteral(":/plainseat/icons/layout.svg"),
                        QStringLiteral("布局"));
    sidebar->addFooterItem(QStringLiteral(":/plainseat/icons/settings.svg"),
                           QStringLiteral("设置"));

    sidebar->connectStack(m_stack);

    root->addWidget(sidebar);
    root->addWidget(m_stack, 1);
}

PlainSeatPage::~PlainSeatPage() {
    // 先销毁配置再删除模板（配置已把模板结构复制进文档树）。
    delete m_settingsConfig;
    m_settingsConfig = nullptr;
    delete m_settingsTemplate;
    m_settingsTemplate = nullptr;
}

QWidget *PlainSeatPage::buildSettingsPage() {
    auto *page = new QWidget(this);
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    auto *widget = new we::config::WConfigWidget(m_settingsConfig, page);
    widget->setWindowFlags(Qt::Widget);
    widget->setItemAdjuster(
        QStringLiteral("About"), QStringLiteral("Content"),
        [](we::config::WConfigItemWidget *item) {
            QWidget *host = item ? item->editorWidget() : nullptr;
            if (!host || !host->layout() || host->layout()->count() > 0)
                return;
            host->layout()->addWidget(buildAboutPanel(host));
        });
    v->addWidget(widget);

    // 保存成功后，独立运行时把基础设置与样式同步回宿主配置。
    connect(widget, &QDialog::accepted, page, [this]() {
        if (PPlugin && PPlugin->isActiveMainWidget())
            we::config::WCoreSettings::syncToHost(m_settingsConfig);
    });
    // 取消：内嵌模式下 WConfigWidget 会隐藏自身，这里重新显示以保持页面可见。
    connect(widget, &QDialog::rejected, widget, [widget]() { widget->show(); });

    return page;
}
