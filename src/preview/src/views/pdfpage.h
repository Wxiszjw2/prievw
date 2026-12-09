// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "pdfdocument.h"

#include "base/signal.h"
#include "base/thread_pool.h"
#include "ui/view.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace cutefish::ui {
class BusyIndicator;
class DialogButton;
class Label;
}

class FindCard;
class GoToPageCard;
class PasswordDialog;
class PdfView;

// A PDF or convertible office document (.doc, .docx, .ppt, .pptx, .odt,
// .odp, .ods, .xlsx, .rtf) under the header: converts office docs on a
// worker thread when needed, then renders pages via PdfDocument/PdfView.
class PdfPage : public cutefish::ui::View
{
public:
    PdfPage();
    ~PdfPage() override;

    // Opens the file on a worker; onStateChanged tells how it went. Keeps
    // the zoom and the place when it is the file shown, written over.
    void load(const std::string& path);
    void clear();
    void retranslate();

    // Null before load() or while converting an office document.
    PdfDocument* document() const { return m_document.get(); }
    const std::string& path() const { return m_path; }
    bool isReady() const;
    bool hasFailed() const;
    PdfView* view() const { return m_view; }
    // The view's top inset, under the header; the cards and the message
    // keep below it.
    void setTopInset(double inset);

    // The password dialog, over the window.
    void askPassword();
    bool asksPassword() const;
    PasswordDialog* passwordDialog() const { return m_password.get(); }

    void showFind();
    void findNext(bool backwards);
    void showGoToPage();
    // The find or go to page card is open.
    bool showsCard() const;
    FindCard* findCard() const { return m_find; }
    GoToPageCard* goToPageCard() const { return m_goToPage; }

    // Opened, locked or unreadable.
    std::function<void()> onStateChanged;
    // The document is about to go, for a new one or none.
    std::function<void()> onDocumentReplaced;

protected:
    void layout() override;

private:
    void openPdfFile(const std::string& pdfPath);
    void stateChanged();
    void searchChanged();
    void closeCards();
    void updateMessage();

    std::string m_path;
    std::string m_pdfPath;
    std::unique_ptr<PdfDocument> m_document;
    std::vector<cutefish::base::Subscription> m_subscriptions;
    PdfView* m_view;
    FindCard* m_find;
    GoToPageCard* m_goToPage;
    cutefish::ui::BusyIndicator* m_busy;
    cutefish::ui::Label* m_message;
    cutefish::ui::DialogButton* m_unlock;
    std::unique_ptr<PasswordDialog> m_password;
    cutefish::base::Job m_convertJob;
    bool m_converting = false;
    bool m_convertFailed = false;
    // To keep across a reload of the file shown.
    bool m_keepsView = false;
    double m_keptZoom = 0;
    bool m_keptFitted = true;
    cutefish::ui::PointF m_keptPosition;
};
