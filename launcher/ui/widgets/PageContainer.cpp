// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
 *  Copyright (C) 2023 TheKodeToad <TheKodeToad@proton.me>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "PageContainer.h"
#include "BuildConfig.h"
#include "PageContainer_p.h"

#include <QAbstractButton>
#include <QDialogButtonBox>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSortFilterProxyModel>
#include <QStackedLayout>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <utility>

#include "settings/SettingsObject.h"

#include "ui/widgets/IconLabel.h"

#include "Application.h"
#include "DesktopServices.h"

class PageEntryFilterModel : public QSortFilterProxyModel {
   public:
    explicit PageEntryFilterModel(QObject* parent = nullptr) : QSortFilterProxyModel(parent) {}

    void setSearchText(const QString& text)
    {
        m_search = text.trimmed();
        invalidateFilter();
    }

   protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override
    {
        auto* const model = static_cast<PageModel*>(sourceModel());
        auto* const page = model->pages().at(sourceRow);
        if (!page->shouldDisplay()) {
            return false;
        }
        if (m_search.isEmpty() || page->displayName().contains(m_search, Qt::CaseInsensitive)) {
            return true;
        }
        auto* widget = dynamic_cast<QWidget*>(page);
        return widget && pageTextMatches(widget, m_search);
    }

   private:
    static bool pageTextMatches(QWidget* page, const QString& needle)
    {
        auto matches = [&needle](QString text) {
            text.remove('&');
            return text.contains(needle, Qt::CaseInsensitive);
        };
        const auto widgets = page->findChildren<QWidget*>();
        for (auto* widget : widgets) {
            if (auto* label = qobject_cast<QLabel*>(widget)) {
                if (matches(label->text())) {
                    return true;
                }
            } else if (auto* button = qobject_cast<QAbstractButton*>(widget)) {
                if (matches(button->text())) {
                    return true;
                }
            } else if (auto* group = qobject_cast<QGroupBox*>(widget)) {
                if (matches(group->title())) {
                    return true;
                }
            } else if (auto* tabs = qobject_cast<QTabWidget*>(widget)) {
                for (int i = 0; i < tabs->count(); i++) {
                    if (matches(tabs->tabText(i))) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    QString m_search;
};

PageContainer::PageContainer(BasePageProvider* pageProvider, QString defaultId, QWidget* parent, bool railMode)
    : QWidget(parent), m_proxyModel(new PageEntryFilterModel(this)), m_model(new PageModel(this)), m_railMode(railMode)
{
    createUI();
    useSidebarStyle(true);

    int counter = 0;
    auto pages = pageProvider->getPages();
    for (auto* page : pages) {
        auto* widget = dynamic_cast<QWidget*>(page);
        widget->setParent(this);
        page->stackIndex = m_pageStack->addWidget(widget);
        page->listIndex = counter;
        page->setParentContainer(this);
        counter++;
        page->updateExtraInfo = [this](const QString& id, const QString& info) {
            if (m_currentPage && id == m_currentPage->id()) {
                m_header->setText(m_currentPage->displayName() + info);
            }
        };
    }
    m_model->setPages(pages);

    m_proxyModel->setSourceModel(m_model);
    m_proxyModel->setFilterCaseSensitivity(Qt::CaseInsensitive);

    m_pageList->setIconSize(QSize(pageIconSize, pageIconSize));
    m_pageList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_pageList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_pageList->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    m_pageList->setModel(m_proxyModel);
    if (m_sidebarFrame && !m_railMode) {
        m_sidebarFrame->setFixedWidth(qBound(190, m_pageList->sizeHint().width() + 24, 250));
    }
    connect(m_pageList->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &PageContainer::currentChanged);
    m_pageStack->setStackingMode(QStackedLayout::StackOne);
    m_pageList->setFocus();
    selectPage(std::move(defaultId));
}

bool PageContainer::selectPage(QString pageId)
{
    // now find what we want to have selected...
    auto* page = m_model->findPageEntryById(pageId);
    QModelIndex index;
    if (page) {
        index = m_proxyModel->mapFromSource(m_model->index(page->listIndex));
    }
    if (!index.isValid()) {
        index = m_proxyModel->index(0, 0);
    }
    if (index.isValid()) {
        m_pageList->setCurrentIndex(index);
        return true;
    }
    return false;
}

BasePage* PageContainer::getPage(QString pageId)
{
    return m_model->findPageEntryById(pageId);
}

BasePage* PageContainer::selectedPage() const
{
    return m_currentPage;
}

const QList<BasePage*>& PageContainer::getPages() const
{
    return m_model->pages();
}

void PageContainer::refreshContainer()
{
    m_proxyModel->invalidate();
    if (!m_currentPage->shouldDisplay()) {
        auto index = m_proxyModel->index(0, 0);
        if (index.isValid()) {
            m_pageList->setCurrentIndex(index);
        } else {
            // FIXME: unhandled corner case: what to do when there's no page to select?
        }
    }
}

void PageContainer::createUI()
{
    m_pageStack = new QStackedLayout;
    m_pageList = new PageView;
    m_pageList->setObjectName(QStringLiteral("pageSidebarList"));
    m_header = new QLabel();
    m_header->setObjectName(QStringLiteral("pageHeading"));

    QFont headerLabelFont = m_header->font();
    headerLabelFont.setBold(true);
    const int pointSize = headerLabelFont.pointSize();
    if (pointSize > 0) {
        headerLabelFont.setPointSize(pointSize + 2);
    }
    m_header->setFont(headerLabelFont);

    m_pageStack->setContentsMargins(0, 0, 0, 0);
    m_pageStack->addWidget(new QWidget(this));

    if (!APPLICATION->settings()->get("ExperimentalModrinthStyle").toBool()) {
        auto* headerHLayout = new QHBoxLayout;
        const int leftMargin = APPLICATION->style()->pixelMetric(QStyle::PM_LayoutLeftMargin);
        headerHLayout->addSpacerItem(new QSpacerItem(leftMargin, 0, QSizePolicy::Fixed, QSizePolicy::Ignored));
        headerHLayout->addWidget(m_header);
        headerHLayout->setContentsMargins(0, 6, 0, 0);

        m_layout = new QGridLayout;
        m_layout->addLayout(headerHLayout, 0, 1, 1, 1);
        m_layout->addWidget(m_pageList, 0, 0, 3, 1);
        m_layout->addLayout(m_pageStack, 1, 1, 1, 1);
        m_layout->setColumnStretch(1, 4);
        m_layout->setContentsMargins(0, 0, 0, 0);
        setLayout(m_layout);
        return;
    }

    if (m_railMode) {
        m_pageList->setObjectName(QStringLiteral("settingsRailList"));
        m_header->setObjectName(QStringLiteral("settingsHeading"));
        m_pageList->setProperty("_afroraRail", true);
        m_pageList->setFrameShape(QFrame::NoFrame);

        auto* rootLayout = new QHBoxLayout(this);
        rootLayout->setContentsMargins(16, 16, 16, 16);
        rootLayout->setSpacing(12);

        m_sidebarFrame = new QFrame(this);
        m_sidebarFrame->setObjectName(QStringLiteral("settingsRail"));
        m_sidebarFrame->setFixedWidth(64);
        auto* sidebarLayout = new QVBoxLayout(m_sidebarFrame);
        sidebarLayout->setContentsMargins(8, 8, 8, 8);
        sidebarLayout->setSpacing(0);
        sidebarLayout->addWidget(m_pageList);
        rootLayout->addWidget(m_sidebarFrame);

        auto* content = new QWidget(this);
        content->setObjectName(QStringLiteral("settingsContent"));
        m_contentLayout = new QVBoxLayout(content);
        m_contentLayout->setContentsMargins(2, 2, 0, 0);
        m_contentLayout->setSpacing(12);

        auto* headingRow = new QHBoxLayout;
        headingRow->setContentsMargins(0, 0, 0, 0);
        headingRow->setSpacing(10);
        headingRow->addWidget(m_header);
        headingRow->addStretch(1);
        m_search = new QLineEdit(content);
        m_search->setObjectName(QStringLiteral("settingsSearch"));
        m_search->setPlaceholderText(tr("Поиск по настройкам…"));
        m_search->setClearButtonEnabled(true);
        m_search->setFixedWidth(230);
        headingRow->addWidget(m_search);
        m_contentLayout->addLayout(headingRow);

        connect(m_search, &QLineEdit::textChanged, this, &PageContainer::setSearchText);
        auto* findShortcut = new QShortcut(QKeySequence::Find, this);
        connect(findShortcut, &QShortcut::activated, this, [this] {
            m_search->setFocus();
            m_search->selectAll();
        });

        auto* headerLine = new QFrame(content);
        headerLine->setObjectName(QStringLiteral("settingsHeaderLine"));
        headerLine->setFixedHeight(1);
        m_contentLayout->addWidget(headerLine);

        auto* pageScroll = new QScrollArea(content);
        pageScroll->setObjectName(QStringLiteral("pageScroll"));
        pageScroll->setFrameShape(QFrame::NoFrame);
        pageScroll->setWidgetResizable(true);
        pageScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto* pageHost = new QWidget(pageScroll);
        pageHost->setObjectName(QStringLiteral("pageHost"));
        pageHost->setLayout(m_pageStack);
        pageScroll->setWidget(pageHost);
        m_contentLayout->addWidget(pageScroll, 1);

        m_footerFrame = new QFrame(content);
        m_footerFrame->setObjectName(QStringLiteral("pageFooter"));
        m_footerLayout = new QVBoxLayout(m_footerFrame);
        m_footerLayout->setContentsMargins(0, 10, 0, 0);
        m_footerLayout->setSpacing(0);
        m_footerAdded = true;
        m_contentLayout->addWidget(m_footerFrame);

        rootLayout->addWidget(content, 1);
        setLayout(rootLayout);
        return;
    }

    m_pageList->setProperty("_afroraCard", true);
    m_pageList->setFrameShape(QFrame::NoFrame);

    auto* rootLayout = new QHBoxLayout(this);
    rootLayout->setContentsMargins(14, 14, 14, 14);
    rootLayout->setSpacing(14);

    m_sidebarFrame = new QFrame(this);
    m_sidebarFrame->setObjectName(QStringLiteral("pageSidebar"));
    auto* sidebarLayout = new QVBoxLayout(m_sidebarFrame);
    sidebarLayout->setContentsMargins(8, 8, 8, 8);
    sidebarLayout->setSpacing(0);
    sidebarLayout->addWidget(m_pageList);
    rootLayout->addWidget(m_sidebarFrame);

    auto* contentFrame = new QFrame(this);
    contentFrame->setObjectName(QStringLiteral("pageContent"));
    m_contentLayout = new QVBoxLayout(contentFrame);
    m_contentLayout->setContentsMargins(18, 16, 18, 16);
    m_contentLayout->setSpacing(12);

    auto* headingRow = new QHBoxLayout;
    headingRow->setContentsMargins(0, 0, 0, 0);
    headingRow->setSpacing(0);
    headingRow->addWidget(m_header);
    headingRow->addStretch(1);
    m_contentLayout->addLayout(headingRow);

    auto* headerLine = new QFrame(contentFrame);
    headerLine->setObjectName(QStringLiteral("pageHeaderLine"));
    headerLine->setFixedHeight(1);
    m_contentLayout->addWidget(headerLine);

    auto* pageScroll = new QScrollArea(contentFrame);
    pageScroll->setObjectName(QStringLiteral("pageScroll"));
    pageScroll->setFrameShape(QFrame::NoFrame);
    pageScroll->setWidgetResizable(true);
    pageScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* pageHost = new QWidget(pageScroll);
    pageHost->setObjectName(QStringLiteral("pageHost"));
    pageHost->setLayout(m_pageStack);
    pageScroll->setWidget(pageHost);
    m_contentLayout->addWidget(pageScroll, 1);

    m_footerFrame = new QFrame(contentFrame);
    m_footerFrame->setObjectName(QStringLiteral("pageFooter"));
    m_footerLayout = new QVBoxLayout(m_footerFrame);
    m_footerLayout->setContentsMargins(0, 10, 0, 0);
    m_footerLayout->setSpacing(0);

    rootLayout->addWidget(contentFrame, 1);
    setLayout(rootLayout);
}

void PageContainer::retranslate()
{
    if (m_currentPage) {
        m_header->setText(m_currentPage->displayName());
    }

    for (auto* page : m_model->pages()) {
        page->retranslate();
    }
}

void PageContainer::addButtons(QWidget* buttons)
{
    if (m_layout) {
        m_layout->addWidget(buttons, 2, 1, 1, 2);
        return;
    }
    if (!m_footerAdded) {
        m_contentLayout->addWidget(m_footerFrame);
        m_footerAdded = true;
    }
    m_footerLayout->addWidget(buttons);
}

void PageContainer::addButtons(QLayout* buttons)
{
    if (m_layout) {
        m_layout->addLayout(buttons, 2, 1, 1, 2);
        return;
    }
    if (!m_footerAdded) {
        m_contentLayout->addWidget(m_footerFrame);
        m_footerAdded = true;
    }
    m_footerLayout->addLayout(buttons);
}

void PageContainer::useSidebarStyle(bool sidebar)
{
    m_pageList->setProperty("_kde_side_panel_view", sidebar);
}

void PageContainer::showPage(int row)
{
    if (m_currentPage) {
        m_currentPage->closed();
    }
    if (row != -1) {
        m_currentPage = m_model->pages().at(row);
    } else {
        m_currentPage = nullptr;
    }
    if (m_currentPage) {
        m_pageStack->setCurrentIndex(m_currentPage->stackIndex);
        m_header->setText(m_currentPage->displayName());
        m_currentPage->opened();
    } else {
        m_pageStack->setCurrentIndex(0);
        m_header->setText(QString());
    }
}

void PageContainer::help()
{
    if (m_currentPage) {
        QString pageId = m_currentPage->helpPage();
        if (pageId.isEmpty()) {
            return;
        }
        DesktopServices::openUrl(QUrl(BuildConfig.HELP_URL.arg(pageId)));
    }
}

void PageContainer::setSearchText(const QString& text)
{
    static_cast<PageEntryFilterModel*>(m_proxyModel)->setSearchText(text);
    QTimer::singleShot(30, this, [this] {
        if (!m_currentPage) {
            return;
        }
        const QString query = m_search ? m_search->text().trimmed() : QString();
        QModelIndex current;
        bool nameMatched = query.isEmpty() || m_currentPage->displayName().contains(query, Qt::CaseInsensitive);
        if (!nameMatched) {
            for (auto* candidate : m_model->pages()) {
                if (!candidate->shouldDisplay() || !candidate->displayName().contains(query, Qt::CaseInsensitive)) {
                    continue;
                }
                QModelIndex index = m_proxyModel->mapFromSource(m_model->index(candidate->listIndex));
                if (index.isValid()) {
                    current = index;
                    break;
                }
            }
        }
        if (!current.isValid()) {
            auto* page = m_model->findPageEntryById(m_currentPage->id());
            current = page ? m_proxyModel->mapFromSource(m_model->index(page->listIndex)) : QModelIndex();
        }
        if (!current.isValid()) {
            current = m_proxyModel->index(0, 0);
        }
        if (!current.isValid()) {
            m_pageList->selectionModel()->clearSelection();
            return;
        }
        auto* target = m_model->pages().at(m_proxyModel->mapToSource(current).row());
        m_pageList->selectionModel()->setCurrentIndex(current, QItemSelectionModel::NoUpdate);
        m_pageList->selectionModel()->select(current, QItemSelectionModel::ClearAndSelect);
        if (m_currentPage != target) {
            showPage(target->listIndex);
        }
    });
}

void PageContainer::currentChanged(const QModelIndex& current)
{
    if (!current.isValid()) {
        return;
    }
    int selectedIndex = m_proxyModel->mapToSource(current).row();

    Q_ASSERT(selectedIndex < m_model->pages().size() && selectedIndex >= 0);

    auto* selected = m_model->pages().at(selectedIndex);
    auto* previous = m_currentPage;

    emit selectedPageChanged(previous, selected);

    showPage(selectedIndex);
}

bool PageContainer::prepareToClose()
{
    if (!saveAll()) {
        return false;
    }
    if (m_currentPage) {
        m_currentPage->closed();
    }
    return true;
}

bool PageContainer::saveAll()
{
    for (auto* page : m_model->pages()) {
        if (!page->apply()) {
            return false;
        }
    }
    return true;
}

void PageContainer::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslate();
    }
    QWidget::changeEvent(event);
}
