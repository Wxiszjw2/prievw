// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/geometry.h"

#include <functional>
#include <memory>

namespace cutefish::ui {
class View;
class Window;
}

// A frosted glass popover anchored under the header's transparency button:
// toggles Always-on-Top floating mode, adjusts window opacity (25%..100%),
// and offers touch-friendly window size controls.
class FloatingPanel
{
public:
    FloatingPanel(cutefish::ui::Window* parent, cutefish::ui::View* anchor);
    ~FloatingPanel();

    FloatingPanel(const FloatingPanel&) = delete;
    FloatingPanel& operator=(const FloatingPanel&) = delete;

    void show(bool floating, double opacity);
    void close();
    bool isOpen() const;
    void setValues(bool floating, double opacity);

    std::function<void(bool floating)> onFloatingChanged;
    std::function<void(double opacity)> onOpacityChanged;
    std::function<void(cutefish::ui::SizeF size)> onResizePreset;
    std::function<void(double factor)> onResizeStep;
    std::function<void()> onClosed;

private:
    class Content;

    cutefish::ui::Window* m_parent = nullptr;
    cutefish::ui::View* m_anchor = nullptr;
    std::unique_ptr<cutefish::ui::Window> m_popup;
    Content* m_content = nullptr;
};
