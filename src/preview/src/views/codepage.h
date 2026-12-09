// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "base/thread_pool.h"
#include "ui/view.h"

#include <functional>
#include <string>

namespace cutefish::ui {
class BusyIndicator;
class Label;
}

class CodeView;
class FindCard;

// A code / text document page under the header: loads and highlights on a
// worker thread, shows a FindCard for searching, and displays a message if
// unreadable.
class CodePage : public cutefish::ui::View
{
public:
    CodePage();
    ~CodePage() override;

    void load(const std::string& path);
    void clear();
    void retranslate();

    const std::string& path() const { return m_path; }
    bool isReady() const { return m_ready; }
    bool failed() const { return m_failed; }
    CodeView* view() const { return m_view; }

    void setTopInset(double inset);
    void showFind();
    void findNext(bool backwards);
    bool showsCard() const;

    std::function<void()> onStateChanged;

protected:
    void layout() override;

private:
    void searchChanged();
    void closeCards();

    std::string m_path;
    bool m_ready = false;
    bool m_failed = false;
    CodeView* m_view = nullptr;
    FindCard* m_find = nullptr;
    cutefish::ui::BusyIndicator* m_busy = nullptr;
    cutefish::ui::Label* m_message = nullptr;
    cutefish::base::Job m_job;
};
