// Calculator+: the page and what lies between it and calc.hpp.
#include "app.hpp"
#include "xaml.gen.h"
#include "calc.hpp"
#include "viewport.hpp"
using namespace Windows::Graphics::Display;
using namespace Windows::ApplicationModel::DataTransfer;

struct Calculator : App {
    Calc calc; Page p; bool second = false, wide = false, listing = false;
    Ref<ITextBlock> number, line; Ref<IInspectable> list;

    ViewportTrial trial;
    Ref<IDispatcherTimer> timer;
    double width = 0, height = 0;
    Text outcome, changed;
    i64 deadline = 0;
    double initial_w = 0, initial_h = 0;

    void report() {
        Text t = Text::of((int)width) + u"×" + Text::of((int)height) + u" DIP " + outcome;
        if (changed.size()) t = t + u" (" + changed + u")";
        set(p.find<IMenuFlyoutItem>(u"bounds"), &IMenuFlyoutItem::put_Text, t.h);
    }
    void resize() {
        if (trial.samples && width > 0 && height > 0 && (width != initial_w || height != initial_h))
            changed = Text::of((int)width) + u"×" + Text::of((int)height);
        wide = trial.beside(width, height);
        layout();
        report();
    }
    void stop_trial() {
        trial.samples = 0;
        if (timer) set(timer, &IDispatcherTimer::Stop);
        set(p.find<IMenuFlyoutItem>(u"fit"), &IMenuFlyoutItem::put_Text, Text(tr(u"Try adaptive layout", u"试用自适应布局")).h);
        resize();
    }
    void sample() {
        if (!trial.samples) return;
        if (!--trial.samples || now() >= deadline) { stop_trial(); return; }
        auto info = ask(statics<IDisplayInformationStatics>(u"Windows.Graphics.Display.DisplayInformation"), &IDisplayInformationStatics::GetForCurrentView);
        auto raw = as<IDisplayInformation4>(info);
        auto density = as<IDisplayInformation2>(info);
        u32 w = 0, h = 0;
        double scale = 0;
        if (!raw || !density || raw->get_ScreenWidthInRawPixels(&w) < 0 ||
            raw->get_ScreenHeightInRawPixels(&h) < 0 || density->get_RawPixelsPerViewPixel(&scale) < 0) {
            outcome = u"N/A";
            stop_trial();
            return;
        }
        if (trial.sample(w, h, scale) != ViewportTrial::Resize) return;
        auto view = as<IApplicationView3>(ask(statics<IApplicationViewStatics2>(u"Windows.UI.ViewManagement.ApplicationView"), &IApplicationViewStatics2::GetForCurrentView));
        bool accepted = false;
        bool ok = view && view->TryResizeView({float(w / scale), float(h / scale)}, &accepted) >= 0;
        if (w != 1440) outcome = !ok ? u"N/A" : accepted ? tr(u"Accepted", u"已接受") : tr(u"Declined", u"已拒绝");
        report();
    }
    void toggle_trial() {
        if (trial.samples) { stop_trial(); return; }
        trial = {901};
        deadline = now() + 90;
        initial_w = width;
        initial_h = height;
        changed = Text();
        outcome = tr(u"Waiting", u"等待");
        set(p.find<IMenuFlyoutItem>(u"fit"), &IMenuFlyoutItem::put_Text, Text(tr(u"Stop adaptive layout", u"停止自适应布局")).h);
        if (!timer) timer = every(100, [this] { sample(); });
        else set(timer, &IDispatcherTimer::Start);
        sample();
        resize();
    }

    // Opt-in app-scoped observation of the documented ProjectionManager API.
    // Save only the probe's own short numeric/status record in this app's local store.
    Ref<IDispatcherTimer> projection_timer;
    int projection_count = 0;
    bool projection_seen = false;
    i64 projection_deadline = 0;
    void projection_record(const Text& status) {
        store.put(u"projection_probe", status);
        store.save();
        chrome_row(u"projection_result", status);
    }
    void projection_sample() {
        if (!projection_deadline) return;
        if (now() >= projection_deadline || projection_count >= 61) {
            projection_deadline = 0;
            set(projection_timer, &IDispatcherTimer::Stop);
            chrome_row(u"projection_check", u"Check projection availability");
            return;
        }
        const Text label = Text(u"P ") + Text::of(++projection_count) + u": ";
        projection_record(label + u"pending");
        auto projection = statics<IProjectionManagerStatics>(u"Windows.UI.ViewManagement.ProjectionManager");
        bool available = false;
        HRESULT hr = projection ? projection->get_ProjectionDisplayAvailable(&available) : E_NOINTERFACE;
        if (hr >= 0 && available) projection_seen = true;
        projection_record(label + (hr < 0 ? hex((u32)hr) : Text(available ? u"yes" : u"no")) +
                          (projection_seen ? u" (seen yes)" : u" (seen no)"));
    }
    void toggle_projection_probe() {
        if (projection_deadline) {
            projection_deadline = 0;
            set(projection_timer, &IDispatcherTimer::Stop);
            chrome_row(u"projection_check", u"Check projection availability");
            return;
        }
        projection_count = 0;
        projection_seen = false;
        projection_deadline = now() + 120;
        chrome_row(u"projection_check", u"Stop projection check");
        if (!projection_timer) projection_timer = every(2000, [this] { projection_sample(); });
        else set(projection_timer, &IDispatcherTimer::Start);
        projection_sample();
    }

    // Ordinary, opt-in ProjectionManager test of this app's own second view.
    // This is a fixed test card, never a fake Continuum desktop or welcome screen.
    Ref<ICoreDispatcher> projected_dispatcher;
    Ref<IDispatcherTimer> projected_timer;
    i32 projected_id = -1, anchor_id = -1;
    i64 projected_deadline = 0, projected_sample_due = 0;
    bool projected_busy = false, projected_geometry_pending = false, projected_update_spent = false;
    void projected_status(const Text& status) {
        store.put(u"projected_view_probe", status);
        store.save();
        chrome_row(u"project_view_result", status);
    }
    // Measure the actual view rather than interpreting successful projection as
    // proof of a secondary output. Microsoft documents a primary-display fallback.
    struct ProjectionGeometry {
        u32 raw_w = 0, raw_h = 0;
        i32 dip_w = 0, dip_h = 0, percent = 0;
        i32 window_x = 0, window_y = 0, window_w = 0, window_h = 0;
        bool raw_ok = false, bounds_ok = false, window_ok = false;
        int ready = 0;
    };
    static void read_projection_geometry(ProjectionGeometry& g) {
        auto info = ask(statics<IDisplayInformationStatics>(u"Windows.Graphics.Display.DisplayInformation"),
                        &IDisplayInformationStatics::GetForCurrentView);
        auto raw = as<IDisplayInformation4>(info);
        auto density = as<IDisplayInformation2>(info);
        double scale = 0;
        if (density && density->get_RawPixelsPerViewPixel(&scale) >= 0 && scale >= 0.25 && scale <= 16.0)
            g.percent = (i32)(scale * 100.0 + 0.5);
        g.raw_ok = raw && raw->get_ScreenWidthInRawPixels(&g.raw_w) >= 0 &&
                   raw->get_ScreenHeightInRawPixels(&g.raw_h) >= 0 &&
                   g.raw_w > 0 && g.raw_h > 0 && g.raw_w <= 16384 && g.raw_h <= 16384;
        auto v = as<IApplicationView2>(ask(statics<IApplicationViewStatics2>(u"Windows.UI.ViewManagement.ApplicationView"),
                                            &IApplicationViewStatics2::GetForCurrentView));
        Rect bounds{};
        g.bounds_ok = v && v->get_VisibleBounds(&bounds) >= 0 &&
                      bounds.Width > 0 && bounds.Height > 0 && bounds.Width <= 16384 && bounds.Height <= 16384;
        if (g.bounds_ok) { g.dip_w = (i32)bounds.Width; g.dip_h = (i32)bounds.Height; }
        auto w = ask(statics<IWindowStatics>(u"Windows.UI.Xaml.Window"), &IWindowStatics::get_Current);
        Rect window{};
        g.window_ok = w && w->get_Bounds(&window) >= 0 &&
                      window.X >= -16384 && window.X <= 16384 && window.Y >= -16384 && window.Y <= 16384 &&
                      window.Width > 0 && window.Height > 0 && window.Width <= 16384 && window.Height <= 16384;
        if (g.window_ok) {
            g.window_x = (i32)window.X; g.window_y = (i32)window.Y;
            g.window_w = (i32)window.Width; g.window_h = (i32)window.Height;
        }
        __atomic_store_n(&g.ready, 1, __ATOMIC_RELEASE);
    }
    static Text geometry_text(const char16_t* label, ProjectionGeometry& g) {
        if (!__atomic_load_n(&g.ready, __ATOMIC_ACQUIRE)) return Text(label) + u": unavailable";
        Text raw = g.raw_ok ? Text::of((i32)g.raw_w) + u"x" + Text::of((i32)g.raw_h) : Text(u"N/A");
        Text dip = g.bounds_ok ? Text::of(g.dip_w) + u"x" + Text::of(g.dip_h) : Text(u"N/A");
        const Text scale = g.percent > 0 ? Text::of(g.percent) + u"%" : Text(u"N/A");
        return Text(label) + u": " + raw + u" / " + dip + u" @ " + scale;
    }
    static Text window_text(const char16_t* label, ProjectionGeometry& g) {
        if (!__atomic_load_n(&g.ready, __ATOMIC_ACQUIRE) || !g.window_ok)
            return Text(label) + u": unavailable";
        return Text(label) + u": " + Text::of(g.window_x) + u"," + Text::of(g.window_y) + u" " +
               Text::of(g.window_w) + u"x" + Text::of(g.window_h);
    }
    void geometry_record(const char16_t* key, const Text& value) {
        store.put(key, value);
        store.save();
        chrome_row(key, value);
    }
    Job<> sample_projected_view() {
        if (projected_id < 0 || !projected_dispatcher || projected_geometry_pending) co_return;
        projected_geometry_pending = true;
        const i32 measured_id = projected_id;
        ProjectionGeometry anchor;
        read_projection_geometry(anchor);
        geometry_record(u"project_anchor_geometry", geometry_text(u"Anchor", anchor));
        geometry_record(u"project_anchor_window", window_text(u"Anchor win", anchor));
        geometry_record(u"project_view_geometry", u"View: measuring");
        geometry_record(u"project_view_window", u"View win: measuring");
        // The RunAsync delegate is synchronous. Its awaited action completes
        // before this live coroutine reads the scalar results.
        ProjectionGeometry secondary;
        Ref<IAsyncAction> action;
        HRESULT hr = projected_dispatcher->RunAsync(CoreDispatcherPriority::Normal, fn([&secondary] {
            read_projection_geometry(secondary);
        }), action.out());
        if (hr >= 0 && action) { auto result = co_await action; hr = result.hr; }
        else if (hr >= 0) hr = E_FAIL;
        if (measured_id == projected_id) {
            geometry_record(u"project_view_geometry", hr < 0 ? Text(u"View: ") + hex((u32)hr) : geometry_text(u"View", secondary));
            geometry_record(u"project_view_window", hr < 0 ? Text(u"View win: ") + hex((u32)hr) : window_text(u"View win", secondary));
        }
        projected_geometry_pending = false;
    }
    // Explicit, one-shot change of the application's own projected XAML view.
    // The operator can record committed display counts on either side of this
    // action. It changes no output topology, access, or native shell state.
    Job<> update_projected_view() {
        if (projected_busy || projected_geometry_pending) co_return;
        if (projected_id < 0 || !projected_dispatcher) {
            geometry_record(u"project_view_update", u"Change: no active test view");
            co_return;
        }
        if (projected_update_spent) co_return;
        projected_update_spent = true;
        projected_busy = true;
        const i32 measured_id = projected_id;
        struct Change {
            HRESULT before = E_FAIL, after = E_FAIL, put = E_FAIL, read = E_FAIL;
            bool was = false, visible = false, same = false;
            int ready = 0;
        } change;
        Ref<IAsyncAction> action;
        HRESULT hr = projected_dispatcher->RunAsync(CoreDispatcherPriority::Normal, fn([&change] {
            auto w = ask(statics<IWindowStatics>(u"Windows.UI.Xaml.Window"), &IWindowStatics::get_Current);
            if (w) {
                change.before = w->get_Visible(&change.was);
                auto root = xaml<IUIElement>(u"<Grid Background='#C45A12'><TextBlock Foreground='White' FontSize='32' Text='WINDROID - UPDATED TEST' HorizontalAlignment='Center' VerticalAlignment='Center'/></Grid>");
                change.put = root ? w->put_Content(root.p) : E_NOINTERFACE;
                if (change.put >= 0) {
                    Ref<IUIElement> actual;
                    change.read = w->get_Content(actual.out());
                    change.same = change.read >= 0 && actual.p == root.p;
                }
                change.after = w->get_Visible(&change.visible);
            }
            __atomic_store_n(&change.ready, 1, __ATOMIC_RELEASE);
        }), action.out());
        if (hr >= 0 && action) { auto result = co_await action; hr = result.hr; }
        else if (hr >= 0) hr = E_FAIL;
        if (measured_id == projected_id) {
            if (hr < 0 || !__atomic_load_n(&change.ready, __ATOMIC_ACQUIRE)) {
                geometry_record(u"project_view_update", Text(u"Change: ") + hex((u32)(hr < 0 ? hr : E_FAIL)));
            } else {
                auto visibility = [](HRESULT result, bool visible) -> Text {
                    return result < 0 ? hex((u32)result) : Text(visible ? u"yes" : u"no");
                };
                geometry_record(u"project_view_visibility", Text(u"Visible: ") + visibility(change.before, change.was)
                                + u" -> " + visibility(change.after, change.visible));
                geometry_record(u"project_view_update", change.put < 0 ? Text(u"Set: ") + hex((u32)change.put)
                                : change.read < 0 ? Text(u"Read: ") + hex((u32)change.read)
                                : Text(change.same ? u"Change: set + same element" : u"Change: set + other element"));
            }
        }
        projected_busy = false;
    }
    void close_projected_view() {
        if (projected_timer) set(projected_timer, &IDispatcherTimer::Stop);
        projected_deadline = projected_sample_due = 0;
        if (projected_dispatcher) {
            Ref<IAsyncAction> close;
            projected_dispatcher->RunAsync(CoreDispatcherPriority::Normal, fn([] {
                auto w = ask(statics<IWindowStatics>(u"Windows.UI.Xaml.Window"), &IWindowStatics::get_Current);
                if (w) set(w, &IWindow::Close);
            }), close.out());
        }
        projected_dispatcher = {};
        projected_id = anchor_id = -1;
        projected_update_spent = false;
        chrome_row(u"project_view_check", u"Project test view");
    }
    Job<> toggle_projected_view() {
        using namespace Windows::ApplicationModel::Core;
        if (projected_busy) co_return;
        projected_busy = true;
        auto pm = statics<IProjectionManagerStatics>(u"Windows.UI.ViewManagement.ProjectionManager");
        if (projected_id >= 0) {
            projected_status(u"Stopping test view");
            Ref<IAsyncAction> stop;
            HRESULT hr = pm ? pm->StopProjectingAsync(projected_id, anchor_id, stop.out()) : E_NOINTERFACE;
            if (hr >= 0 && stop) { auto stopped = co_await stop; hr = stopped.hr; }
            else if (hr >= 0) hr = E_FAIL;
            close_projected_view();
            projected_status(hr < 0 ? Text(u"Stop: ") + hex((u32)hr) : Text(u"Test view stopped"));
            projected_busy = false;
            co_return;
        }
        bool available = false;
        HRESULT hr = pm ? pm->get_ProjectionDisplayAvailable(&available) : E_NOINTERFACE;
        if (hr < 0 || !available) {
            projected_status(hr < 0 ? Text(u"Availability: ") + hex((u32)hr) : Text(u"No projection display"));
            projected_busy = false;
            co_return;
        }
        auto av = statics<IApplicationViewStatics2>(u"Windows.UI.ViewManagement.ApplicationView");
        auto main = ask(av, &IApplicationViewStatics2::GetForCurrentView);
        hr = main ? main->get_Id(&anchor_id) : E_NOINTERFACE;
        if (hr < 0 || anchor_id < 0) {
            projected_status(Text(u"Anchor: ") + hex((u32)(hr < 0 ? hr : E_FAIL)));
            close_projected_view();
            projected_busy = false;
            co_return;
        }
        geometry_record(u"project_anchor_geometry", u"Anchor: awaiting projection");
        geometry_record(u"project_view_geometry", u"View: awaiting projection");
        geometry_record(u"project_anchor_window", u"Anchor win: awaiting projection");
        geometry_record(u"project_view_window", u"View win: awaiting projection");
        projected_status(u"Creating test view");
        auto core = statics<ICoreImmersiveApplication2>(u"Windows.ApplicationModel.Core.CoreApplication");
        Ref<ICoreApplicationView> view;
        hr = core ? core->CreateNewViewFromMainView(view.out()) : E_NOINTERFACE;
        if (hr < 0 || !view) {
            projected_status(Text(u"Create view: ") + hex((u32)(hr < 0 ? hr : E_FAIL)));
            close_projected_view();
            projected_busy = false;
            co_return;
        }
        auto v2 = as<ICoreApplicationView2>(view);
        projected_dispatcher = ask(v2, &ICoreApplicationView2::get_Dispatcher);
        if (!projected_dispatcher) {
            projected_status(u"No secondary dispatcher");
            close_projected_view();
            projected_busy = false;
            co_return;
        }
        // The second UI is created and accessed only on its own dispatcher.
        // The synchronous callback writes only its HRESULT and view ID into
        // this still-live coroutine frame. Await RunAsync before reading them.
        i32 secondary = -1;
        HRESULT init = E_FAIL;
        Ref<IAsyncAction> prepare;
        hr = projected_dispatcher->RunAsync(CoreDispatcherPriority::Normal, fn([&secondary, &init] {
            auto w = ask(statics<IWindowStatics>(u"Windows.UI.Xaml.Window"), &IWindowStatics::get_Current);
            auto root = xaml<IUIElement>(u"<Grid Background='#1B4265'><TextBlock Foreground='White' FontSize='32' Text='WINDROID - PROJECTION TEST' HorizontalAlignment='Center' VerticalAlignment='Center'/></Grid>");
            HRESULT result = w && root ? w->put_Content(root.p) : E_NOINTERFACE;
            if (result >= 0) result = w->Activate();
            auto local = ask(statics<IApplicationViewStatics2>(u"Windows.UI.ViewManagement.ApplicationView"), &IApplicationViewStatics2::GetForCurrentView);
            i32 id = -1;
            if (result >= 0) result = local ? local->get_Id(&id) : E_NOINTERFACE;
            __atomic_store_n(&secondary, id, __ATOMIC_RELEASE);
            __atomic_store_n(&init, result, __ATOMIC_RELEASE);
        }), prepare.out());
        if (hr >= 0 && prepare) { auto prepared = co_await prepare; hr = prepared.hr; }
        if (hr >= 0) hr = __atomic_load_n(&init, __ATOMIC_ACQUIRE);
        i32 id = __atomic_load_n(&secondary, __ATOMIC_ACQUIRE);
        if (hr < 0 || id < 0 || id == anchor_id) {
            projected_status(Text(u"Prepare view: ") + hex((u32)(hr < 0 ? hr : E_FAIL)));
            close_projected_view();
            projected_busy = false;
            co_return;
        }
        geometry_record(u"project_view_visibility", u"Visible: not checked");
        geometry_record(u"project_view_update", u"Change: awaiting test");
        projected_status(u"Requesting projection");
        Ref<IAsyncAction> start;
        hr = pm->StartProjectingAsync(id, anchor_id, start.out());
        if (hr >= 0 && start) { auto started = co_await start; hr = started.hr; }
        else if (hr >= 0) hr = E_FAIL;
        if (hr < 0) {
            projected_status(Text(u"Projection: ") + hex((u32)hr));
            close_projected_view();
            projected_busy = false;
            co_return;
        }
        projected_id = id;
        projected_status(u"Projection API succeeded (test view)");
        chrome_row(u"project_view_check", u"Stop test view");
        projected_deadline = now() + 150; // bounded time for two manual checkpoints
        projected_sample_due = now() + 4;
        if (!projected_timer) projected_timer = every(1000, [this] {
            if (projected_deadline && now() >= projected_deadline && !projected_busy) { toggle_projected_view().leave(); return; }
            if (projected_sample_due && now() >= projected_sample_due && !projected_busy) {
                projected_sample_due = 0;
                sample_projected_view().leave();
            }
        });
        else set(projected_timer, &IDispatcherTimer::Start);
        projected_busy = false;
        sample_projected_view().leave();
    }

    // Read-only Launcher queries of the fixed original Continuum scheme and package,
    // plus Settings as a positive control. Never activate or change registration.
    bool dock_query_busy = false;
    void dock_query_record(const Text& status) {
        store.put(u"dock_query", status);
        store.save();
        chrome_row(u"dock_result", status);
    }
    void dock_query_control(const char16_t* key, const char16_t* row, const Text& status) {
        store.put(key, status);
        store.save();
        chrome_row(row, status);
    }
    Job<> check_dock_handler() {
        if (dock_query_busy) co_return;
        dock_query_busy = true;
        dock_query_record(u"Continuum handler: querying");
        dock_query_control(u"dock_exact", u"dock_exact_result", u"Exact package: querying");
        dock_query_control(u"dock_control", u"dock_control_result", u"Settings control: querying");
        auto target = ask(statics<IUriRuntimeClassFactory>(u"Windows.Foundation.Uri"),
            &IUriRuntimeClassFactory::CreateUri, Text(u"ms-secondary-screen-controller:").h);
        auto launcher = statics<Windows::System::ILauncherStatics2>(u"Windows.System.Launcher");
        if (!target || !launcher) {
            dock_query_record(u"Continuum handler: API unavailable");
            dock_query_control(u"dock_exact", u"dock_exact_result", u"Exact package: API unavailable");
            dock_query_control(u"dock_control", u"dock_control_result", u"Settings control: API unavailable");
            dock_query_busy = false;
            co_return;
        }
        auto op = ask(launcher, &Windows::System::ILauncherStatics2::QueryUriSupportAsync,
            target.p, Windows::System::LaunchQuerySupportType::Uri);
        if (!op) dock_query_record(u"Continuum handler: API unavailable");
        else {
            auto result = co_await op;
            Text status = result ? Text::of((i32)result.value) : hex((u32)result.hr);
            if (result) switch (result.value) {
                case Windows::System::LaunchQuerySupportStatus::Available: status = u"available (0)"; break;
                case Windows::System::LaunchQuerySupportStatus::AppNotInstalled: status = u"not installed (1)"; break;
                case Windows::System::LaunchQuerySupportStatus::AppUnavailable: status = u"unavailable (2)"; break;
                case Windows::System::LaunchQuerySupportStatus::NotSupported: status = u"not supported (3)"; break;
                case Windows::System::LaunchQuerySupportStatus::Unknown: status = u"unknown (4)"; break;
            }
            dock_query_record(Text(u"Continuum handler: ") + status);
        }
        // The package family comes from the original manifest's exact identity
        // and publisher ID; this is a query only, not a package activation.
        auto exact = ask(launcher, &Windows::System::ILauncherStatics2::QueryUriSupportWithPackageFamilyNameAsync,
            target.p, Windows::System::LaunchQuerySupportType::Uri,
            Text(u"42EB8343-F0BF-4208-BCC6-52F5E308E81B_8wekyb3d8bbwe").h);
        if (!exact) dock_query_control(u"dock_exact", u"dock_exact_result", u"Exact package: API unavailable");
        else {
            auto result = co_await exact;
            dock_query_control(u"dock_exact", u"dock_exact_result", Text(u"Exact package: ") +
                (result ? Text::of((i32)result.value) : hex((u32)result.hr)));
        }
        auto settings = ask(statics<IUriRuntimeClassFactory>(u"Windows.Foundation.Uri"),
            &IUriRuntimeClassFactory::CreateUri, Text(u"ms-settings:").h);
        auto control = settings ? ask(launcher, &Windows::System::ILauncherStatics2::QueryUriSupportAsync,
            settings.p, Windows::System::LaunchQuerySupportType::Uri) : nullptr;
        if (!control) dock_query_control(u"dock_control", u"dock_control_result", u"Settings control: API unavailable");
        else {
            auto result = co_await control;
            dock_query_control(u"dock_control", u"dock_control_result", Text(u"Settings control: ") +
                (result ? Text::of((i32)result.value) : hex((u32)result.hr)));
        }
        dock_query_busy = false;
    }

    // App-scoped public StatusBar and ApplicationView APIs. This measures a
    // real visibility request, not a workaround for the display driver.
    bool chrome_busy = false, chrome_hide_next = false;
    void chrome_row(const char16_t* name, const Text& text) {
        set(p.find<IMenuFlyoutItem>(name), &IMenuFlyoutItem::put_Text, text.h);
    }
    static Text chrome_rect(HRESULT hr, Rect r) {
        if (hr < 0) return hex((u32)hr);
        return Text::of((int)r.X) + u"," + Text::of((int)r.Y) + u" " + Text::of((int)r.Width) + u"x" + Text::of((int)r.Height);
    }
    void chrome_view() {
        auto view = ask(statics<IApplicationViewStatics2>(u"Windows.UI.ViewManagement.ApplicationView"), &IApplicationViewStatics2::GetForCurrentView);
        auto v2 = as<IApplicationView2>(view);
        auto v3 = as<IApplicationView3>(view);
        bool suppress = false, full = false;
        Rect visible{};
        HRESULT s = v2 ? v2->get_SuppressSystemOverlays(&suppress) : E_NOINTERFACE;
        HRESULT f = v3 ? v3->get_IsFullScreenMode(&full) : E_NOINTERFACE;
        HRESULT r = v2 ? v2->get_VisibleBounds(&visible) : E_NOINTERFACE;
        chrome_row(u"chrome_flags", Text(u"Sup ") + (s < 0 ? hex((u32)s) : Text::of((int)suppress)) +
                   u" FS " + (f < 0 ? hex((u32)f) : Text::of((int)full)) + u" " + chrome_rect(r, visible));
    }
    Job<> show_status_bar() {
        if (chrome_busy) co_return;
        chrome_busy = true;
        chrome_view();
        auto factory = statics<IStatusBarStatics>(u"Windows.UI.ViewManagement.StatusBar");
        Ref<IStatusBar> bar;
        HRESULT found = factory ? factory->GetForCurrentView(bar.out()) : E_NOINTERFACE;
        if (found < 0 || !bar) {
            chrome_row(u"chrome_status", Text(u"Status get: ") + hex((u32)(found < 0 ? found : E_FAIL)));
            chrome_busy = false;
            co_return;
        }
        Rect before{}, after{};
        HRESULT b = bar->get_OccludedRect(&before);
        Ref<IAsyncAction> action;
        const bool hide = chrome_hide_next;
        HRESULT begin = hide ? bar->HideAsync(action.out()) : bar->ShowAsync(action.out()), end = begin;
        chrome_row(u"chrome_status", Text(hide ? u"Hide call: " : u"Show call: ") + hex((u32)begin));
        if (begin >= 0) {
            if (action) { auto result = co_await action; end = result.hr; }
            else end = E_FAIL;
        }
        co_await Pause{300};
        HRESULT a = bar->get_OccludedRect(&after);
        chrome_row(u"chrome_status", Text(hide ? u"Hide " : u"Show ") + hex((u32)begin) + u"/" + hex((u32)end));
        if (begin >= 0 && end >= 0) {
            chrome_hide_next = !hide;
            chrome_row(u"show_status", Text(chrome_hide_next ? tr(u"Hide status bar", u"隐藏状态栏") : tr(u"Show status bar", u"显示状态栏")));
        }
        chrome_row(u"chrome_geometry", Text(u"Bar ") + chrome_rect(b, before) + u" > " + chrome_rect(a, after));
        chrome_view();
        chrome_busy = false;
    }
    Job<> toggle_chrome_fullscreen() {
        if (chrome_busy) co_return;
        chrome_busy = true;
        auto view = as<IApplicationView3>(ask(statics<IApplicationViewStatics2>(u"Windows.UI.ViewManagement.ApplicationView"), &IApplicationViewStatics2::GetForCurrentView));
        bool full = false, accepted = false;
        HRESULT state = view ? view->get_IsFullScreenMode(&full) : E_NOINTERFACE;
        HRESULT hr = state;
        if (state >= 0) hr = full ? view->ExitFullScreenMode() : view->TryEnterFullScreenMode(&accepted);
        chrome_row(u"chrome_overlays", Text(full ? u"Exit FS " : u"Enter FS ") + hex((u32)hr) + (full ? u"" : accepted ? u" yes" : u" no"));
        co_await Pause{300};
        bool after = false;
        if (view && view->get_IsFullScreenMode(&after) >= 0)
            chrome_row(u"fullscreen", Text(after ? tr(u"Exit full-screen", u"退出全屏") : tr(u"Enter full-screen", u"进入全屏")));
        chrome_view();
        chrome_busy = false;
    }
    void show_system_overlays() {
        if (chrome_busy) return;
        auto view = as<IApplicationView3>(ask(statics<IApplicationViewStatics2>(u"Windows.UI.ViewManagement.ApplicationView"), &IApplicationViewStatics2::GetForCurrentView));
        HRESULT hr = view ? view->ShowStandardSystemOverlays() : E_NOINTERFACE;
        chrome_row(u"chrome_overlays", Text(u"Overlays ") + hex((u32)hr));
        chrome_view();
    }

    Page start() override {
        p = page(xaml_main); number = p.find<ITextBlock>(u"number"); line = p.find<ITextBlock>(u"line"); list = p.find<IInspectable>(u"list");
        calc.unpack(store.get(u"calc"));
        Text h = store.get(u"history"); u32 from = 0; Text words;
        for (u32 i = 0; i < h.size(); ++i) { if (h[i] == '\t') words = h.mid(from, i - from), from = i + 1; else if (h[i] == '\n') calc.history.add({words, h.mid(from, i - from)}), from = i + 1; }

        // Each key has the name of what it does as its Tag.
        for (auto panel : {u"keys", u"science", u"memory"})
            for (auto child : each(ask(p.find<IPanel>(panel), &IPanel::get_Children))) {
                auto b = as<IButtonBase>(child); if (!b) continue;
                on(b, &IButtonBase::add_Click, [this](IInspectable* sender, IRoutedEventArgs*) { press(unbox(ask(sender, &IFrameworkElement::get_Tag))); });
            }
        on(p.find<IMenuFlyoutItem>(u"show_status"), &IMenuFlyoutItem::add_Click, [this] { show_status_bar().leave(); });
        on(p.find<IMenuFlyoutItem>(u"fullscreen"), &IMenuFlyoutItem::add_Click, [this] { toggle_chrome_fullscreen().leave(); });
        on(p.find<IMenuFlyoutItem>(u"show_overlays"), &IMenuFlyoutItem::add_Click, [this] { show_system_overlays(); });
        chrome_row(u"projection_result", store.get(u"projection_probe", Text(u"Projection not checked")));
        on(p.find<IMenuFlyoutItem>(u"projection_check"), &IMenuFlyoutItem::add_Click, [this] { toggle_projection_probe(); });
        chrome_row(u"project_view_result", store.get(u"projected_view_probe", Text(u"Test view not run")));
        chrome_row(u"project_view_visibility", store.get(u"project_view_visibility", Text(u"Visible: not checked")));
        chrome_row(u"project_view_update", store.get(u"project_view_update", Text(u"Change: not run")));
        on(p.find<IMenuFlyoutItem>(u"project_update_check"), &IMenuFlyoutItem::add_Click, [this] { update_projected_view().leave(); });
        chrome_row(u"project_anchor_geometry", store.get(u"project_anchor_geometry", Text(u"Anchor: not measured")));
        chrome_row(u"project_view_geometry", store.get(u"project_view_geometry", Text(u"View: not measured")));
        chrome_row(u"project_anchor_window", store.get(u"project_anchor_window", Text(u"Anchor win: not measured")));
        chrome_row(u"project_view_window", store.get(u"project_view_window", Text(u"View win: not measured")));
        on(p.find<IMenuFlyoutItem>(u"project_view_check"), &IMenuFlyoutItem::add_Click, [this] { toggle_projected_view().leave(); });
        chrome_row(u"dock_result", store.get(u"dock_query", Text(u"Continuum handler not checked")));
        chrome_row(u"dock_exact_result", store.get(u"dock_exact", Text(u"Exact package not checked")));
        chrome_row(u"dock_control_result", store.get(u"dock_control", Text(u"Settings control not checked")));
        on(p.find<IMenuFlyoutItem>(u"dock_check"), &IMenuFlyoutItem::add_Click, [this] { check_dock_handler().leave(); });
        on(p.find<IMenuFlyoutItem>(u"fit"), &IMenuFlyoutItem::add_Click, [this] { toggle_trial(); });
        on(p.find<IMenuFlyoutItem>(u"standard"), &IMenuFlyoutItem::add_Click, [this] { mode(false); });
        on(p.find<IMenuFlyoutItem>(u"scientific"), &IMenuFlyoutItem::add_Click, [this] { mode(true); });
        on(p.find<IMenuFlyoutItem>(u"copy"), &IMenuFlyoutItem::add_Click, [this] { copy(); });
        on(p.find<IMenuFlyoutItem>(u"paste"), &IMenuFlyoutItem::add_Click, [this] { paste().leave(); });
        on(p.find<IButtonBase>(u"past"), &IButtonBase::add_Click, [this] { listing = !listing; layout(); });
        on(p.find<IButtonBase>(u"forget"), &IButtonBase::add_Click, [this] { calc.history.clear(); fill(); });
        on(list, &IListViewBase::add_ItemClick, [this](IInspectable*, IItemClickEventArgs* e) {
            u32 i = 0; bool found = false; auto item = ask(e, &IItemClickEventArgs::get_ClickedItem);
            auto items = as<IVector<IInspectable*>>(ask(list, &IItemsControl::get_Items), piid<"IVector<Object>">);
            if (items && items->IndexOf(item, &i, &found) >= 0 && found && i < calc.history.size()) {
                Letters l; Text r = calc.history[i].result; for (u32 k = 0; k < r.size(); ++k) if (r[k] != ',') l.add(r[k]);
                calc.put(Calc::number(text_of(l))); listing = false; layout(); draw();
            }
        });
        on(p.root, &IFrameworkElement::add_SizeChanged, [this](IInspectable*, ISizeChangedEventArgs* e) { auto s = ask(e, &ISizeChangedEventArgs::get_NewSize); width = s.Width; height = s.Height; resize(); });
        menu_on_hold(p.find<IUIElement>(u"display"));
        // A keyboard, if there is one.
        on(ask(ask(statics<IWindowStatics>(u"Windows.UI.Xaml.Window"), &IWindowStatics::get_Current), &IWindow::get_CoreWindow), &ICoreWindow::add_CharacterReceived, [this](ICoreWindow*, ICharacterReceivedEventArgs* e) {
            u32 c = ask(e, &ICharacterReceivedEventArgs::get_KeyCode); char16_t w = (char16_t)c;
            if ((c >= '0' && c <= '9') || c == '.' || c == '+' || c == '-' || c == '*' || c == '/' || c == '%' || c == '=') press(Text(&w, 1));
            else if (calc.scientific && (c == '(' || c == ')' || c == '^' || c == '!')) press(Text(&w, 1));
            else if (c == 8) press(u"rub"); else if (c == 13) press(u"="); else if (c == 27) press(u"C");
        });
        layout(); draw(); fill();
        return p;
    }
    void press(const Text& k) {
        if (k == u"2nd") { second = !second; layout(); return; }
        if (k == u"turn") calc.turn = (Calc::Turn)(((int)calc.turn + 1) % 3);
        else if (k == u"F-E") { calc.settle(); calc.exponents = !calc.exponents; }
        else calc.key(k);
        if (k == u"=") fill();
        draw();
    }
    void mode(bool scientific) { calc.settle(); calc.scientific = scientific; if (!scientific) calc.exponents = false, second = false; layout(); draw(); }
    void draw() {
        write(number, calc.shown()); write(line, calc.line());
        label(p.find<IInspectable>(u"turn"), calc.turn == Calc::Turn::Degrees ? u"DEG" : calc.turn == Calc::Turn::Radians ? u"RAD" : u"GRAD");
        for (auto m : {u"mc", u"mr"}) set(p.find<IUIElement>(m), &IUIElement::put_Opacity, calc.remembers ? 1.0 : 0.4);
        // The end of a long line is what matters.
        auto s = p.find<IScrollViewer>(u"line_scroll"); set(s, &IUIElement::UpdateLayout); set(s, &IScrollViewer::ScrollToHorizontalOffset, 1e6);
    }
    void row(const char16_t* name, double stars) { set(p.find<IRowDefinition>(name), &IRowDefinition::put_Height, GridLength{stars, stars > 0 ? GridUnitType::Star : GridUnitType::Pixel}); }
    void column(const char16_t* name, double stars) { set(p.find<IColumnDefinition>(name), &IColumnDefinition::put_Width, GridLength{stars, stars > 0 ? GridUnitType::Star : GridUnitType::Pixel}); }
    void layout() {
        bool s = calc.scientific; write(p.find<ITextBlock>(u"title"), s ? tr(u"Scientific", u"科学") : tr(u"Standard", u"标准"));
        bool beside = wide && !s;  // the history, where there is room for it
        auto g = statics<IGridStatics>(u"Windows.UI.Xaml.Controls.Grid"); auto science = p.find<IFrameworkElement>(u"science");
        row(u"above", s && !wide ? 3 : 0); column(u"left", s && wide ? 1.2 : 0); show(science, s);
        set(g, &IGridStatics::SetRow, science, wide ? 1 : 0); set(g, &IGridStatics::SetColumn, science, wide ? 0 : 1);
        struct { const char16_t *name, *first, *key, *other, *other_key; } two[] = {{u"sin", u"sin", u"sin", u"sin⁻¹", u"asin"}, {u"cos", u"cos", u"cos", u"cos⁻¹", u"acos"}, {u"tan", u"tan", u"tan", u"tan⁻¹", u"atan"},
            {u"log", u"log", u"log", u"10ˣ", u"ten"}, {u"ln", u"ln", u"ln", u"eˣ", u"e^x"}, {u"pi", u"π", u"pi", u"e", u"e"}, {u"power", u"xʸ", u"^", u"ʸ√x", u"root"}};
        for (auto& t : two) { auto b = p.find<IInspectable>(t.name); label(b, second ? t.other : t.first); set(b, &IFrameworkElement::put_Tag, box(Text(second ? t.other_key : t.key)).p); }
        set(p.find<IControl>(u"second"), &IControl::put_FontWeight, Windows::UI::Text::FontWeight{(u16)(second ? 700 : 400)});
        // Wide: the history has a column of its own beside the keys, or the scientific keys have.
        column(u"side", beside ? 0.6 : 0); auto h = p.find<IFrameworkElement>(u"history");
        set(g, &IGridStatics::SetColumn, h, beside ? 1 : 0); set(g, &IGridStatics::SetRow, h, beside ? 0 : 2); set(g, &IGridStatics::SetRowSpan, h, beside ? 4 : 2);
        show(h, beside || listing); show(p.find<IUIElement>(u"past"), !beside);
    }
    void fill() {
        auto items = as<IVector<IInspectable*>>(ask(list, &IItemsControl::get_Items), piid<"IVector<Object>">); if (!items) return;
        items->Clear();
        for (auto& h : calc.history) {
            auto e = xaml<IFrameworkElement>(u"<StackPanel Margin='0,8' HorizontalAlignment='Right'><TextBlock x:Name='a' FontSize='13' HorizontalAlignment='Right' TextAlignment='Right' TextWrapping='Wrap' Foreground='{ThemeResource SystemControlForegroundBaseMediumBrush}'/>"
                                             u"<TextBlock x:Name='b' FontSize='20' FontWeight='SemiBold' HorizontalAlignment='Right' TextAlignment='Right' TextWrapping='Wrap'/></StackPanel>");
            Page i{e}; write(i.find<ITextBlock>(u"a"), h.words); write(i.find<ITextBlock>(u"b"), h.result); items->Append(e);
        }
        show(p.find<IUIElement>(u"nothing"), !calc.history.size()); show(p.find<IUIElement>(u"forget"), calc.history.size());
    }
    void copy() {
        auto d = create<IDataPackage>(u"Windows.ApplicationModel.DataTransfer.DataPackage"); set(d, &IDataPackage::SetText, calc.wrong ? calc.shown() : calc.plain());
        set(statics<IClipboardStatics>(u"Windows.ApplicationModel.DataTransfer.Clipboard"), &IClipboardStatics::SetContent, d);
        set(statics<IClipboardStatics>(u"Windows.ApplicationModel.DataTransfer.Clipboard"), &IClipboardStatics::Flush);  // so that it outlives the app
    }
    Job<> paste() {
        auto v = ask(statics<IClipboardStatics>(u"Windows.ApplicationModel.DataTransfer.Clipboard"), &IClipboardStatics::GetContent);
        if (!v || !ask(v, &IDataPackageView::Contains, Text(u"Text").h)) co_return;
        auto t = co_await ask(v, &IDataPackageView::GetTextAsync);
        if (t && calc.paste(t.value)) { fill(); draw(); }
    }
    bool back() override { if (!listing || (wide && !calc.scientific)) return false; listing = false; layout(); return true; }
    void keep() override {
        store.put(u"calc", calc.pack()); Letters l; for (auto& h : calc.history) l << h.words << u'\t' << h.result << u'\n';
        store.put(u"history", text_of(l));
    }
};
APP(Calculator)
