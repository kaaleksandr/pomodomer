/**
 * @file ui.h
 * @brief GDI and GDI+ drawing helpers for the timer interface.
 */
#ifndef POMODOMER_UI_H
#define POMODOMER_UI_H

#include <windows.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <cmath>
#include <iterator>
#include <string>

/// @brief Drawing and button helpers for the Win32 interface.
namespace Ui
{
    constexpr COLORREF Background = RGB(21, 25, 22);
    constexpr COLORREF Surface = RGB(32, 38, 33);
    constexpr COLORREF Field = RGB(23, 28, 24);
    constexpr COLORREF Border = RGB(67, 78, 67);
    constexpr COLORREF Ink = RGB(237, 241, 227);
    constexpr COLORREF Muted = RGB(171, 182, 164);
    constexpr COLORREF Lime = RGB(196, 243, 106);
    constexpr COLORREF Mint = RGB(114, 219, 196);
    constexpr COLORREF Amber = RGB(239, 181, 113);

    /// @brief Interpolates RGB channels from first to second.
    /// @param first Starting color.
    /// @param second Ending color.
    /// @param amount Fraction of the second color, from zero to one.
    inline COLORREF Blend(COLORREF first, COLORREF second, float amount)
    {
        return RGB(static_cast<BYTE>(GetRValue(first) * (1 - amount) + GetRValue(second) * amount),
                   static_cast<BYTE>(GetGValue(first) * (1 - amount) + GetGValue(second) * amount),
                   static_cast<BYTE>(GetBValue(first) * (1 - amount) + GetBValue(second) * amount));
    }

    /// @brief Converts a Win32 color to an opaque GDI+ color.
    /// @param color Win32 RGB value to convert.
    inline Gdiplus::Color Color(COLORREF color)
    {
        return Gdiplus::Color(255, GetRValue(color), GetGValue(color), GetBValue(color));
    }

    /// @brief Fills a panel or rule, optionally adding a one-pixel inside border.
    inline void Rect(HDC dc, int x, int y, int width, int height,
                     COLORREF fill, COLORREF border = CLR_INVALID)
    {
        const RECT bounds = {x, y, x + width, y + height};
        const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, fill);
        FillRect(dc, &bounds, brush);
        if (border != CLR_INVALID)
        {
            SetDCBrushColor(dc, border);
            FrameRect(dc, &bounds, brush);
        }
    }

    /// @brief Draws one vertically centered line with an ellipsis when the text exceeds the rectangle.
    /// @param dc Destination device context.
    /// @param text String to draw.
    /// @param font Font used to measure and draw the text.
    /// @param color Text color.
    /// @param area Bounding rectangle in device coordinates.
    /// @param alignment Horizontal DrawText alignment flag.
    inline void Text(HDC dc, const std::wstring& text, HFONT font, COLORREF color,
                     RECT area, UINT alignment = DT_LEFT)
    {
        HGDIOBJ previous = SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, color);
        DrawTextW(dc, text.c_str(), -1, &area, alignment | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(dc, previous);
    }

    /// @brief Draws the contour lines and survey grid behind the countdown instrument.
    inline void DialBackdrop(HDC dc, int x, int y, int width, int height)
    {
        Rect(dc, x, y, width, height, Field, Border);
        const COLORREF grid = Blend(Field, Border, 0.28f);
        for (int col = 24; col < width - 1; col += 24)
        {
            Rect(dc, x + col, y + 1, 1, height - 2, grid);
        }
        for (int row = 24; row < height - 1; row += 24)
        {
            Rect(dc, x + 1, y + row, width - 2, 1, grid);
        }
        Gdiplus::Graphics g(dc);
        g.SetClip(Gdiplus::Rect(x + 1, y + 1, width - 2, height - 2));
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::Pen contour(Color(Blend(Field, Border, 0.65f)), 1.0f);
        // Two landforms enter from opposite edges of the instrument window.
        const Gdiplus::PointF slope[] = {{-86, -37}, {-44, -50}, {-18, -78}, {22, -86},
                                         {49, -55}, {76, -41}, {92, -7}, {70, 19},
                                         {55, 55}, {13, 67}, {-29, 49}, {-75, 38}};
        for (int side = 0; side < 2; ++side)
        {
            const float originX = side == 0 ? x - 5.0f : x + width + 9.0f;
            const float originY = side == 0 ? y + height - 45.0f : y + 32.0f;
            for (int level = 0; level < 9; ++level)
            {
                const float scale = 0.36f + level * 0.16f;
                Gdiplus::PointF points[std::size(slope)];
                for (std::size_t i = 0; i < std::size(slope); ++i)
                {
                    points[i].X = originX + scale * (side == 0 ? slope[i].X * 1.18f : slope[i].Y);
                    points[i].Y = originY + scale * (side == 0 ? slope[i].Y : -slope[i].X * 1.2f);
                }
                g.DrawClosedCurve(&contour, points, static_cast<INT>(std::size(points)));
            }
        }
    }

    /// @brief Draws a calibrated scale and a clockwise arc for the remaining interval.
    inline void Dial(HDC dc, int cx, int cy, int radius, double remaining, COLORREF accent)
    {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        const int diameter = 2 * radius;
        Gdiplus::SolidBrush face(Color(Field));
        g.FillEllipse(&face, cx - radius, cy - radius, diameter, diameter);
        Gdiplus::Pen rim(Color(Border));
        g.DrawEllipse(&rim, cx - radius, cy - radius, diameter, diameter);
        Gdiplus::Pen minor(Color(Border), 1.0f);
        Gdiplus::Pen major(Color(Muted), 2.0f);
        constexpr double turn = 6.283185307179586;
        for (int tick = 0; tick < 60; ++tick)
        {
            const bool index = tick % 5 == 0;
            const float dx = static_cast<float>(std::sin(tick * turn / 60));
            const float dy = -static_cast<float>(std::cos(tick * turn / 60));
            const float outer = radius - 4.0f;
            const float inner = outer - (index ? 10.0f : 5.0f);
            g.DrawLine(index ? &major : &minor, cx + outer * dx, cy + outer * dy,
                       cx + inner * dx, cy + inner * dy);
        }
        const int r = radius - 21;
        Gdiplus::Pen track(Color(Border), 4.0f);
        g.DrawEllipse(&track, cx - r, cy - r, r * 2, r * 2);
        Gdiplus::Pen indicator(Color(accent), 4.0f);
        if (remaining >= 1.0)
        {
            g.DrawEllipse(&indicator, cx - r, cy - r, r * 2, r * 2);
        }
        else if (remaining > 0.0)
        {
            g.DrawArc(&indicator, cx - r, cy - r, r * 2, r * 2, -90.0f, static_cast<float>(remaining * 360));
        }
        const Gdiplus::Point index[] = {{cx - 4, cy - radius + 1}, {cx + 4, cy - radius + 1}, {cx, cy - radius + 10}};
        Gdiplus::SolidBrush marker(Color(accent));
        g.FillPolygon(&marker, index, 3);
    }

    /// @brief Paints a rectangle through a compatible bitmap when available.
    /// @tparam Draw Callable accepting a device context and four integer coordinates and dimensions.
    /// @param target Destination device context.
    /// @param area Rectangle to repaint in target coordinates.
    /// @param draw Callback invoked as draw(dc, x, y, width, height). The origin is relative to dc,
    ///        and the width and height are the dimensions of the repaint area in pixels.
    template <typename Draw>
    void PaintBuffered(HDC target, const RECT& area, Draw draw)
    {
        const int width = area.right - area.left;
        const int height = area.bottom - area.top;
        if (width <= 0 || height <= 0)
        {
            return;
        }
        HDC buffer = CreateCompatibleDC(target);
        HBITMAP bitmap = buffer ? CreateCompatibleBitmap(target, width, height) : nullptr;
        HGDIOBJ previous = bitmap ? SelectObject(buffer, bitmap) : nullptr;
        if (previous)
        {
            draw(buffer, 0, 0, width, height);
            BitBlt(target, area.left, area.top, width, height, buffer, 0, 0, SRCCOPY);
            SelectObject(buffer, previous);
        }
        else
        {
            draw(target, area.left, area.top, width, height);
        }
        if (bitmap)
        {
            DeleteObject(bitmap);
        }
        if (buffer)
        {
            DeleteDC(buffer);
        }
    }

    constexpr UINT_PTR ButtonSubclassId = 1;

    /// @brief Tracks hover state and requests a repaint when the pointer enters or leaves a button.
    /// @param window Window receiving the message.
    /// @param message Win32 message identifier.
    /// @param wParam First message-specific value supplied by the sender.
    /// @param lParam Second message-specific value supplied by the sender.
    /// @param subclassId Identifier used to update or remove this subclass.
    /// @param hover Subclass data indicating whether the pointer is over the enabled button.
    inline LRESULT CALLBACK ButtonProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                                            UINT_PTR subclassId, DWORD_PTR hover)
    {
        if (message == WM_MOUSEMOVE)
        {
            RECT area = {};
            GetClientRect(window, &area);
            const POINTS cursor = MAKEPOINTS(lParam);
            const bool inside = IsWindowEnabled(window) && PtInRect(&area, {cursor.x, cursor.y});
            if (inside != (hover != 0))
            {
                if (inside)
                {
                    TRACKMOUSEEVENT track = {sizeof(TRACKMOUSEEVENT), TME_LEAVE, window, 0};
                    TrackMouseEvent(&track);
                }
                SetWindowSubclass(window, ButtonProcedure, subclassId, inside);
                InvalidateRect(window, nullptr, FALSE);
            }
        }
        else if (message == WM_MOUSELEAVE || (message == WM_ENABLE && !wParam))
        {
            if (hover)
            {
                SetWindowSubclass(window, ButtonProcedure, subclassId, 0);
                InvalidateRect(window, nullptr, FALSE);
            }
        }
        else if (message == WM_ERASEBKGND)
        {
            return 1;
        }
        else if (message == WM_NCDESTROY)
        {
            RemoveWindowSubclass(window, ButtonProcedure, subclassId);
        }
        return DefSubclassProc(window, message, wParam, lParam);
    }

    /// @brief Enables owner drawing and installs hover tracking on a button.
    /// @param window Button control to subclass.
    inline void StyleButton(HWND window)
    {
        SetWindowLongPtrW(window, GWL_STYLE,
                          (GetWindowLongPtrW(window, GWL_STYLE) & ~BS_TYPEMASK) | BS_OWNERDRAW);
        SetWindowSubclass(window, ButtonProcedure, ButtonSubclassId, 0);
    }

    /// @brief Draws an owner-drawn button using its hover, press, focus, and enabled states.
    /// @param item Owner-draw request containing the button window, bounds, and state.
    /// @param font Font for the button caption.
    /// @param accent Color used for the primary button and hover feedback.
    /// @param primary True for a filled accent-colored button.
    /// @param parent Color behind the button.
    inline void Button(const DRAWITEMSTRUCT& item, HFONT font, COLORREF accent,
                       bool primary, COLORREF parent)
    {
        DWORD_PTR hover = 0;
        GetWindowSubclass(item.hwndItem, ButtonProcedure, ButtonSubclassId, &hover);
        const bool pressed = (item.itemState & ODS_SELECTED) != 0;
        COLORREF fill = primary ? accent : Field;
        COLORREF edge = primary ? accent : Border;
        COLORREF text = primary ? Background : Ink;
        if (hover || pressed)
        {
            fill = Blend(fill, primary ? (pressed ? Field : Ink) : accent, pressed ? 0.23f : 0.13f);
            edge = accent;
        }
        if (item.itemState & ODS_DISABLED)
        {
            fill = parent;
            edge = Border;
            text = Muted;
        }
        wchar_t label[128] = {};
        GetWindowTextW(item.hwndItem, label, 128);
        PaintBuffered(item.hDC, item.rcItem, [&](HDC dc, int x, int y, int width, int height)
        {
            Rect(dc, x, y, width, height, fill, edge);
            Text(dc, label, font, text, {x + 6, y + (pressed ? 1 : 0), x + width - 6, y + height}, DT_CENTER);
            if ((item.itemState & ODS_FOCUS) && !(item.itemState & ODS_NOFOCUSRECT))
            {
                RECT focus = {x + 4, y + 4, x + width - 4, y + height - 4};
                DrawFocusRect(dc, &focus);
            }
        });
    }
    /// @brief Paints the checkbox face while the native button handles toggling and accessibility.
    inline void Checkbox(const NMCUSTOMDRAW& draw, HFONT font)
    {
        HWND window = draw.hdr.hwndFrom;
        const bool checked = SendMessageW(window, BM_GETCHECK, 0, 0) == BST_CHECKED;
        const bool enabled = IsWindowEnabled(window) != FALSE;
        const bool hot = (draw.uItemState & (CDIS_HOT | CDIS_SELECTED)) != 0;
        const bool focused = GetFocus() == window && !(SendMessageW(window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
        const RECT area = draw.rc;
        Rect(draw.hdc, area.left, area.top, area.right - area.left, area.bottom - area.top, Surface);
        const int x = area.left + 1;
        const int y = (area.top + area.bottom - 16) / 2;
        const COLORREF mark = enabled ? Lime : Muted;
        const COLORREF outline = (hot || focused) ? mark : Muted;
        Rect(draw.hdc, x, y, 16, 16, checked ? mark : Field, checked ? mark : outline);
        if (checked)
        {
            Gdiplus::Graphics graphics(draw.hdc);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::Pen pen(Color(Field), 2.0f);
            const Gdiplus::Point check[] = {{x + 3, y + 8}, {x + 6, y + 11}, {x + 12, y + 4}};
            graphics.DrawLines(&pen, check, 3);
        }
        wchar_t label[128] = {};
        GetWindowTextW(window, label, 128);
        Text(draw.hdc, label, font, enabled ? Ink : Muted, {x + 24, area.top, area.right - 2, area.bottom});
        if (focused)
        {
            RECT focus = {x + 22, area.top + 2, area.right - 1, area.bottom - 2};
            DrawFocusRect(draw.hdc, &focus);
        }
    }

    /// @brief Paints the collapsed selector with the selected language and a dropdown chevron.
    inline void DrawSelector(HWND window, HDC target)
    {
        RECT area = {};
        GetClientRect(window, &area);
        const bool focused = GetFocus() == window;
        const bool open = SendMessageW(window, CB_GETDROPPEDSTATE, 0, 0) != FALSE;
        wchar_t label[64] = {};
        GetWindowTextW(window, label, 64);
        HFONT font = reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0));
        PaintBuffered(target, area, [&](HDC dc, int x, int y, int width, int height)
        {
            Rect(dc, x, y, width, height, Field, focused || open ? Lime : Border);
            Text(dc, label, font, Ink, {x + 12, y, x + width - 32, y + height});
            const int cx = x + width - 17;
            const int cy = y + height / 2;
            const int rise = open ? -2 : 2;
            Gdiplus::Graphics graphics(dc);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::Pen pen(Color(Muted), 1.5f);
            const Gdiplus::Point chevron[] = {{cx - 4, cy - rise}, {cx, cy + rise}, {cx + 4, cy - rise}};
            graphics.DrawLines(&pen, chevron, 3);
        });
    }

    /// @brief Replaces only the painted face of the native dropdown list selector.
    inline LRESULT CALLBACK SelectorProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                                              UINT_PTR id, DWORD_PTR)
    {
        switch (message)
        {
            case WM_PAINT:
            {
                PAINTSTRUCT paint = {};
                DrawSelector(window, BeginPaint(window, &paint));
                EndPaint(window, &paint);
                return 0;
            }
            case WM_PRINTCLIENT:
            case WM_PRINT:
                DrawSelector(window, reinterpret_cast<HDC>(wParam));
                return 0;
            case WM_ERASEBKGND:
                return 1;
            case WM_SETFOCUS:
            case WM_KILLFOCUS:
            case CB_SETCURSEL:
                InvalidateRect(window, nullptr, FALSE);
                break;
            case WM_NCDESTROY:
                RemoveWindowSubclass(window, SelectorProcedure, id);
                break;
        }
        return DefSubclassProc(window, message, wParam, lParam);
    }
}

#endif
