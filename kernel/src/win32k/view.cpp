// Programs in windows of their own: the display can show single windows apart from the desktop
// (host.cpp), each in a view that the window then fills. And the screen, whose size may change.
//
// Only one side takes input at a time, the desktop or one view: Display::front says which. Windows
// of the others are not in its way, though all share the coordinates of one screen.
#include <algorithm>

#include "../log.hpp"
#include "../nls.hpp"
#include "../syscall.hpp"
#include "draw.hpp"
#include "host.hpp"
#include "panel.hpp"
#include "rim.hpp"
#include "window.hpp"

namespace pn::win32k {

i32 screen_w() { return display().w; }
i32 screen_h() { return display().h; }

PanelMode current_panel_mode() {
    UserGuard guard;
    return {static_cast<u32>(screen_w()), static_cast<u32>(screen_h())};
}

// ---- the size of the screen ---------------------------------------------------------------

namespace {

// The desktop's own picture, until a program paints it: a plain blue, a little darker towards the bottom.
void paint_background(i32 w, i32 h) {
    Display& d = display();
    const u64 size = u64(w) * u64(h) * 4;
    if (size > d.background_size) {  // the old one stays: a program may be drawing on it
        d.background = shm_alloc(size);
        d.background_size = size;
    }
    for (i32 y = 0; y < h; ++y) {
        u32 k = static_cast<u32>(y * 40 / h);
        std::fill_n(gp<u32>(d.background) + size_t(y) * w, w, 0x000A3A8A - 0x000100 * (k / 2) - k);
    }
}

}  // namespace

void display_init(int w, int h) {
    display().w = w;
    display().h = h;
    paint_background(w, h);
    display().dirty = Rect{0, 0, w, h};
}

void resize_screen(i32 w, i32 h) {
    Display& d = display();
    if (w == d.w && h == d.h) return;
    const Rect old{0, 0, d.w, d.h};
    cancel_panel_contacts();
    d.w = w;
    d.h = h;
    d.gate.change(now_ms());
    if (d.gate.confirmed) {
        const auto scale = panel_detail::effective({static_cast<u32>(w), static_cast<u32>(h)}, scale_trial_active(), tablet_density_active()).scale;
        PN_INFO("[display] requested %dx%d generation %llu virtual scale %u%% estimated effective %ux%u",
                w, h, static_cast<unsigned long long>(d.gate.ticket()), scale,
                static_cast<u32>(w) * 100 / scale, static_cast<u32>(h) * 100 / scale);
    }
    paint_background(w, h);
    d.dirty = Rect{0, 0, w, h};
    if (!session_has(SLOT_SHARED) || !session_has(SLOT_WINDOWS) || !session_has(SLOT_QUEUES)) return;
    // What the taskbar takes stays as wide.
    Rect& work = work_area();
    const Rect took{work.left, work.top, old.right - work.right, old.bottom - work.bottom};
    screen_in_monitor();
    set_work_area(0, Rect{took.left, took.top, w - took.right, h - took.bottom});
    fill_screen_metrics(server_info());
    desktop()->rect() = desktop()->client() = virtual_screen();
    set_cursor_pos(input_state().x, input_state().y);
    ++layout_generation();
    for (Window* k = desktop()->first_child(); k; k = k->next()) {
        if (k->server_proc) continue;
        display_change_later(k);
    }
}

// ---- windows in views ---------------------------------------------------------------------

namespace {

Window* root_owner(Window* w) {
    w = w->top();
    while (w && w->owner() && w->owner()->visible()) w = w->owner()->top();
    return w;
}

bool of_shell(Window* w) {
    if (!w->cls) return false;
    std::u16string n = str(w->cls->name);
    return n == u"Progman" || n == u"WorkerW" || n == u"Shell_TrayWnd" || n.starts_with(u"Pnt");
}

}  // namespace

bool main_window(Window* w) {
    if (!w->visible() || w->server_proc || w->destroying || !w->top_level() || of_shell(w)) return false;
    if (w->exstyle() & 0x40000 /*WS_EX_APPWINDOW*/) return true;
    if (w->exstyle() & (WS_EX_TOOLWINDOW | 0x08000000 /*WS_EX_NOACTIVATE*/)) return false;
    if (w->owner() && w->owner()->visible()) return false;
    return !w->text.empty() && w->rect().width() > 1;
}

u64 view_of(Window* w) {
    if (!display().views) return 0;
    Window* r = root_owner(w);
    if (!r || r == desktop()) return 0;
    if (r->view_w) return r->hwnd;
    if (main_window(r)) return 0;
    // A menu, a tip and the like, without an owner: with its thread's window, or its program's.
    u64 same = 0;
    for (Window* k = desktop()->first_child(); k; k = k->next()) {
        if (!k->view_w) continue;
        if (k->tid == r->tid) return k->hwnd;
        if (k->pid == r->pid) same = k->hwnd;
    }
    return same;
}

bool in_front_view(Window* w) { return !display().views || view_of(w) == display().front; }

Rect virtual_screen() {
    // Do not initialize the shared user area from its own constructor.
    const auto t = display().external.facilities.topology({u32(screen_w()), u32(screen_h())});
    const auto r = t.bounds();
    return {r[0], r[1], r[2], r[3]};
}

unsigned screen_source(Window* w) {
    const auto t = display().external.facilities.topology({u32(screen_w()), u32(screen_h())});
    if (t.count == 1 || !w) return 0;
    const auto r = w->rect();
    return t.source_for_rect({r.left, r.top, r.right, r.bottom});
}

Rect screen_for(Window* w) {
    if (Window* v = w ? window(view_of(w)) : nullptr) return Rect{0, 0, v->view_w, v->view_h};
    const auto t = display().external.facilities.topology({u32(screen_w()), u32(screen_h())});
    const auto r = t.outputs[screen_source(w)].rectangle();
    return {r[0], r[1], r[2], r[3]};
}

// Puts a window where it belongs after its view or the screen has another size. On its own thread.
void fit_window(Call& c, Window* w, u64 ticket) {
    if (ticket && display().live.target && ticket == display().gate.ticket() &&
        w->cls && w->top_level() && w->visible() && !w->owner() && !w->view_w &&
        !(w->style() & WS_MINIMIZE) && !w->destroying) {
        const Rect before = w->rect(), client = w->client();
        if (!before.left && !before.top && !client.left && !client.top &&
            before.right == client.right && before.bottom == client.bottom &&
            display().live.follows(ticket, str(w->cls->name), before.width(), before.height())) {
            // Normal WINDOWPOS processing on the owning thread. The app
            // can constrain the request or destroy its window in a callback.
            const auto handle = w->hwnd;
            const int width = screen_w(), height = screen_h();
            const bool ok = set_window_pos(c, w, 0, 0, 0, width, height, 0x14);
            auto* current = window(handle);
            if (ticket == display().gate.ticket() && current == w)
                PN_DISPLAY_SAMPLE(8, "viewport %d %d %d %d %llu", before.width(), before.height(),
                                  ok ? current->client().width() : 0, ok ? current->client().height() : 0,
                                  static_cast<unsigned long long>(ticket));
            return;
        }
    }
    const bool sizes = (w->style() & WS_THICKFRAME) != 0;
    if (w->view_w) {
        if (w->style() & WS_MINIMIZE) show_window(c, w, 9);
        if (w->dead) return;
        if (!w->viewed) {
            w->viewed = true;
            w->was_free = !(w->style() & WS_MAXIMIZE);
            if (sizes && w->was_free) show_window(c, w, 3);
            if (w->dead) return;
        }
        Rect r = w->rect();
        if (sizes) {
            const i32 b = (w->style() & WS_CAPTION) ? frame_width(w) : 0;
            r = Rect{-b, (w->style() & WS_CAPTION) ? -b : 0, w->view_w + b, w->view_h + b};
        } else {
            r = offset(r, std::max(0, (w->view_w - r.width()) / 2) - r.left, std::max(0, (w->view_h - r.height()) / 2) - r.top);
        }
        set_window_pos(c, w, 0, r.left, r.top, r.width(), r.height(), 0x14);
        return;
    }
    if (w->viewed) {
        w->viewed = false;
        if (sizes && w->was_free && (w->style() & WS_MAXIMIZE)) show_window(c, w, 9);
        if (w->dead) return;
    }
    if (!w->visible() || (w->style() & WS_MINIMIZE) || of_shell(w)) return;
    if (w->style() & WS_MAXIMIZE) {
        MinMaxInfo mm = min_max_info(c, w);
        if (!w->dead) set_window_pos(c, w, 0, mm.max_pos[0], mm.max_pos[1], mm.max_size[0], mm.max_size[1], 0x14);
    } else if (main_window(w)) {  // its caption within reach
        const Rect r = w->rect(), work = work_area(screen_source(w));
        const i32 x = std::max(work.left, std::min(r.left, work.right - r.width()));
        const i32 y = std::max(work.top, std::min(r.top, work.bottom - r.height()));
        if (x != r.left || y != r.top) set_window_pos(c, w, 0, x, y, 0, 0, 0x15);
    }
}

void set_view(Window* w, i32 cx, i32 cy) {
    if (w->view_w == cx && w->view_h == cy) return;
    if (!w->view_w && cx) ++display().views;
    if (w->view_w && !cx) --display().views;
    damage(w->rect());
    w->view_w = cx;
    w->view_h = cy;
    if (!cx && display().front == w->hwnd) display().front = 0;
    fit_later(w);
}

void view_gone(Window* w) {
    if (!w->view_w) return;
    w->view_w = w->view_h = 0;
    --display().views;
    if (display().front == w->hwnd) display().front = 0;
}

void bring_to_front(u64 view) {
    Display& d = display();
    d.front = window(view) && window(view)->view_w ? view : 0;
    Queue* q = find_queue(foreground_thread());
    Window* now = q ? window(q->active) : nullptr;
    if (now && in_front_view(now)) return;
    if (d.front) {
        activate(nullptr, window(view));
        return;
    }
    Window* shell = nullptr;
    for (Window* k = desktop()->first_child(); k; k = k->next()) {
        if (!k->visible() || k->server_proc || view_of(k) || (k->style() & (WS_MINIMIZE | WS_DISABLED))) continue;
        if (main_window(k)) {
            activate(nullptr, k);
            return;
        }
        if (k->cls && str(k->cls->name) == u"Progman") shell = k;
    }
    if (shell) activate(nullptr, shell);
}

}  // namespace pn::win32k
