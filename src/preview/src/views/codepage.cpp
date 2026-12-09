// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "codepage.h"
#include "cards.h"
#include "codeview.h"

#include "base/file.h"
#include "base/i18n.h"
#include "ui/cell_layout.h"
#include "ui/label.h"
#include "ui/progress_bar.h"
#include "ui/theme.h"

#include <algorithm>
#include <optional>

using namespace cutefish;
using cutefish::i18n::format;
using cutefish::i18n::tr;
using ui::rounding::centeredStart;

static constexpr double kCardInset = 12;

CodePage::CodePage()
{
    m_view = addChild<CodeView>();
    m_view->setBottomCornerRadius(ui::Theme::current().windowRadius);
    m_view->onSearchChanged = [this] { searchChanged(); };

    m_find = addChild<FindCard>();
    m_find->onEdited = [this] { m_view->setSearch(m_find->text()); };
    m_find->onFind = [this](bool backwards) { findNext(backwards); };
    m_find->onClose = [this] { closeCards(); };

    m_busy = addChild<ui::BusyIndicator>();
    m_busy->setVisible(false);

    m_message = addChild<ui::Label>();
    m_message->setVisible(false);
    retranslate();
}

CodePage::~CodePage() = default;

void CodePage::load(const std::string& path)
{
    closeCards();
    m_job.cancel();
    m_path = path;
    m_ready = false;
    m_failed = false;
    m_view->clear();
    m_view->setVisible(false);
    m_message->setVisible(false);
    m_busy->setVisible(true);
    m_busy->setRunning(true);
    requestLayout();

    m_job = base::ThreadPool::global().run(
            [path] {
                std::optional<std::string> contents = base::file::read(path);
                if (!contents) {
                    CodeView::DocumentData err;
                    err.path = path;
                    err.valid = false;
                    return err;
                }
                return CodeView::parse(std::move(*contents), path);
            },
            [this, path](CodeView::DocumentData data) {
                if (path != m_path)
                    return;
                m_busy->setRunning(false);
                m_busy->setVisible(false);
                if (!data.valid) {
                    m_failed = true;
                    m_ready = false;
                    m_view->setVisible(false);
                    m_message->setVisible(true);
                } else {
                    m_failed = false;
                    m_ready = true;
                    m_message->setVisible(false);
                    m_view->setDocument(std::move(data));
                    m_view->setVisible(true);
                }
                requestLayout();
                if (onStateChanged)
                    onStateChanged();
            });
}

void CodePage::clear()
{
    closeCards();
    m_job.cancel();
    m_path.clear();
    m_ready = false;
    m_failed = false;
    m_busy->setRunning(false);
    m_busy->setVisible(false);
    m_message->setVisible(false);
    m_view->clear();
    m_view->setVisible(false);
    requestLayout();
}

void CodePage::retranslate()
{
    m_find->retranslate();
    m_message->setText(tr("This file could not be opened."));
    requestLayout();
}

void CodePage::setTopInset(double inset)
{
    if (inset == m_view->topInset())
        return;
    m_view->setTopInset(inset);
    requestLayout();
}

void CodePage::showFind()
{
    if (!m_ready)
        return;
    const bool wasShown = m_find->isVisible();
    m_find->open();
    if (!wasShown && !m_find->text().empty())
        m_view->setSearch(m_find->text());
    requestLayout();
}

void CodePage::findNext(bool backwards)
{
    if (!m_ready)
        return;
    if (!m_find->isVisible()) {
        if (m_view->searchText().empty()) {
            showFind();
            return;
        }
        m_find->setVisible(true);
        requestLayout();
    }
    m_view->findNext(backwards);
}

bool CodePage::showsCard() const
{
    return m_find->isVisible();
}

void CodePage::closeCards()
{
    if (m_find->isVisible())
        m_view->setSearch({});
    m_find->setVisible(false);
    requestLayout();
}

void CodePage::searchChanged()
{
    const std::string& query = m_view->searchText();
    const int count = m_view->matchCount();
    std::string text;
    if (!query.empty() && count == 0)
        text = tr("No matches");
    else if (count > 0 && m_view->currentMatch() >= 0) {
        text = format(tr("{index} of {count}"),
                      {{"index", std::to_string(m_view->currentMatch() + 1)},
                       {"count", std::to_string(count)}});
    }
    m_find->setCount(text, !query.empty() && count == 0, count > 0);
}

void CodePage::layout()
{
    const ui::RectF rect = localRect();
    m_view->setGeometry(rect);
    const double inset = m_view->topInset();
    const double width = std::min(FindCard::implicitWidth, std::max(0.0, rect.width - kCardInset * 2));
    m_find->setGeometry({rect.width - kCardInset - width, inset + kCardInset, width, FindCard::implicitHeight});

    const double availH = std::max(0.0, rect.height - inset);
    m_busy->setGeometry({centeredStart(rect.width, 22), inset + centeredStart(availH, 22), 22, 22});

    m_message->setColor(ui::Theme::current().text);
    const ui::SizeF msg = m_message->sizeHint();
    m_message->setGeometry({centeredStart(rect.width, msg.width), inset + centeredStart(availH, msg.height),
                            msg.width, msg.height});
}
