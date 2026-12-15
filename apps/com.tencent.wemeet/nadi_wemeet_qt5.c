#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <dlfcn.h>
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Nadi OS Qt5 Wayland integration shim for Tencent Meeting.
 *
 * 1. Toplevel geometry origin normalization:
 *    Qt 5.15 QWaylandWindow::setGeometry_helper stores client-requested (x, y)
 *    into QPlatformWindow::mGeometry even for Wayland xdg_toplevel windows.
 *    Normalizing large non-popup top-level origins to (0, 0) keeps
 *    QWidget::mapToGlobal() aligned with compositor coordinates while
 *    preserving anchor coordinates for Qt::Popup / Qt::Tool and compact
 *    frameless popup candidates.
 *
 * 2. In-window popup promotion (Category 1 popups -> genuine xdg_popup):
 *    Tencent Meeting builds many transient popups/cards (e.g. Leave/End
 *    Meeting card, QFPopupWidget, CommonMenu wrappers, tips) as frameless
 *    Qt::Tool / Qt::Dialog top-levels, which Qt 5.15's libxdg-shell maps to
 *    separate xdg_toplevel windows wrapped in compositor Monet borders.
 *    Promoting qualifying compact frameless popups with a visible host window
 *    to Qt::Popup (grabbing) or Qt::ToolTip (non-grabbing) right before
 *    QWindowPrivate::setVisible / QWindow::setVisible lets Qt 5.15 natively
 *    create true Wayland xdg_popup surfaces anchored via xdg_positioner.
 */

typedef struct {
    int x1;
    int y1;
    int x2;
    int y2;
} QRectPOD;

typedef struct {
    int32_t ref;
    int32_t size;
    uint32_t alloc_flags;
    ptrdiff_t offset;
} QArrayDataPOD;

typedef void (*qpw_set_geometry_fn)(void* self, const QRectPOD* rect);
typedef void (*qwin_set_visible_fn)(void* self, bool visible);
typedef void* (*qpw_ptr_fn)(const void* self);
typedef void* (*qwin_ptr_fn)(const void* win);
typedef void (*qwin_set_ptr_fn)(void* win, void* ptr);
typedef int (*qwin_int_fn)(const void* win);
typedef void (*qwin_set_int_fn)(void* win, int val);
typedef bool (*qwin_bool_fn)(const void* win);
typedef QRectPOD (*qwin_rect_fn)(const void* win);
typedef void (*qobj_qstring_fn)(void** sret, const void* obj);
typedef void (*qarraydata_dealloc_fn)(void* data, size_t object_size, size_t alignment);
typedef void* (*qapp_focus_window_fn)(void);

typedef struct {
    bool initialized;
    qpw_ptr_fn qpw_parent;
    qpw_ptr_fn qpw_window;
    qwin_ptr_fn qwin_parent;
    qwin_ptr_fn qwin_transient_parent;
    qwin_set_ptr_fn qwin_set_transient_parent;
    qwin_int_fn qwin_flags;
    qwin_set_int_fn qwin_set_flags;
    qwin_int_fn qwin_type;
    qwin_bool_fn qwin_is_visible;
    qwin_rect_fn qwin_geometry;
    qobj_qstring_fn qwin_title;
    qobj_qstring_fn qobj_object_name;
    qarraydata_dealloc_fn qarraydata_dealloc;
    qapp_focus_window_fn qapp_focus_window;
} Qt5Syms;

#define PROMO_RING_CAP 64

typedef struct {
    void* win;
    int orig_flags;
    bool promoted;
} PromotedEntry;

static pthread_mutex_t g_sym_lock = PTHREAD_MUTEX_INITIALIZER;
static Qt5Syms g_syms = {0};

static pthread_mutex_t g_promo_lock = PTHREAD_MUTEX_INITIALIZER;
static PromotedEntry g_promo_ring[PROMO_RING_CAP] = {0};
static size_t g_promo_next = 0;

static bool is_wayland_no_x11(void) {
    const char* disp = getenv("DISPLAY");
    if (!disp || disp[0] == '\0')
        return true;
    const char* qpa = getenv("QT_QPA_PLATFORM");
    if (qpa && strncmp(qpa, "wayland", 7) == 0)
        return true;
    return false;
}

static bool env_is_enabled(const char* name) {
    const char* v = getenv(name);
    return v && strcmp(v, "1") == 0;
}

static void* resolve_ver_sym(void* handle, const char* sym, const char* ver) {
    void* fn = dlvsym(handle, sym, ver);
    if (!fn)
        fn = dlsym(handle, sym);
    return fn;
}

static void ensure_qt_syms(void) {
    if (__atomic_load_n(&g_syms.initialized, __ATOMIC_ACQUIRE))
        return;

    pthread_mutex_lock(&g_sym_lock);
    if (!g_syms.initialized) {
        g_syms.qpw_parent = (qpw_ptr_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZNK15QPlatformWindow6parentEv", "Qt_5_PRIVATE_API");
        g_syms.qpw_window = (qpw_ptr_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZNK15QPlatformWindow6windowEv", "Qt_5_PRIVATE_API");
        g_syms.qwin_parent = (qwin_ptr_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZNK7QWindow6parentEv", "Qt_5");
        g_syms.qwin_transient_parent = (qwin_ptr_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZNK7QWindow15transientParentEv", "Qt_5");
        g_syms.qwin_set_transient_parent = (qwin_set_ptr_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZN7QWindow18setTransientParentEPS_", "Qt_5");
        g_syms.qwin_flags = (qwin_int_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZNK7QWindow5flagsEv", "Qt_5");
        g_syms.qwin_set_flags = (qwin_set_int_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZN7QWindow8setFlagsE6QFlagsIN2Qt10WindowTypeEE", "Qt_5");
        g_syms.qwin_type = (qwin_int_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZNK7QWindow4typeEv", "Qt_5");
        g_syms.qwin_is_visible = (qwin_bool_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZNK7QWindow9isVisibleEv", "Qt_5");
        g_syms.qwin_geometry = (qwin_rect_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZNK7QWindow8geometryEv", "Qt_5");
        g_syms.qwin_title = (qobj_qstring_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZNK7QWindow5titleEv", "Qt_5");
        g_syms.qobj_object_name = (qobj_qstring_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZNK7QObject10objectNameEv", "Qt_5");
        g_syms.qarraydata_dealloc = (qarraydata_dealloc_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZN10QArrayData10deallocateEPS_mm", "Qt_5");
        g_syms.qapp_focus_window = (qapp_focus_window_fn)resolve_ver_sym(
            RTLD_DEFAULT, "_ZN15QGuiApplication11focusWindowEv", "Qt_5");
        __atomic_store_n(&g_syms.initialized, true, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&g_sym_lock);
}

static void read_qstring_ascii(const void* obj, qobj_qstring_fn fn, char* out, size_t out_sz) {
    if (!out || out_sz == 0)
        return;
    out[0] = '\0';
    if (!obj || !fn)
        return;

    void* raw = NULL;
    fn(&raw, obj);
    if (!raw)
        return;

    QArrayDataPOD* d = (QArrayDataPOD*)raw;
    if (d->size > 0 && d->size < 65536 && d->offset >= 24 && d->offset <= 64) {
        const uint16_t* u16 = (const uint16_t*)((const char*)d + d->offset);
        size_t copy_len = (size_t)d->size;
        if (copy_len > out_sz - 1)
            copy_len = out_sz - 1;
        for (size_t i = 0; i < copy_len; ++i) {
            uint16_t ch = u16[i];
            out[i] = (ch >= 0x20 && ch <= 0x7e) ? (char)ch : '?';
        }
        out[copy_len] = '\0';
    }

    int32_t r = __atomic_load_n(&d->ref, __ATOMIC_RELAXED);
    if (r > 0 && __atomic_sub_fetch(&d->ref, 1, __ATOMIC_ACQ_REL) == 0) {
        if (g_syms.qarraydata_dealloc)
            g_syms.qarraydata_dealloc(d, sizeof(uint16_t), 8);
    }
}

static bool rect_is_compact_frameless_popup(int flags, const QRectPOD* rect) {
    if (!rect || (flags & 0x00000800 /* Qt::FramelessWindowHint */) == 0)
        return false;
    int w = rect->x2 - rect->x1 + 1;
    int h = rect->y2 - rect->y1 + 1;
    if (w <= 0 || h <= 0 || w > 560 || h > 560)
        return false;
    if (w >= 480 && h <= 180)
        return false;
    return true;
}

static bool contains_any_ci(const char* haystack, const char* const* needles, size_t count) {
    if (!haystack || haystack[0] == '\0')
        return false;
    for (size_t i = 0; i < count; ++i) {
        if (strcasestr(haystack, needles[i]) != NULL)
            return true;
    }
    return false;
}

static void* walk_to_visible_host(void* cand, void* self_qwin) {
    if (!cand || !g_syms.qwin_parent || !g_syms.qwin_is_visible || !g_syms.qwin_geometry)
        return NULL;

    void* cur = cand;
    for (int hop = 0; hop < 16; ++hop) {
        void* p = g_syms.qwin_parent(cur);
        if (!p)
            break;
        cur = p;
    }
    if (!cur || cur == self_qwin)
        return NULL;
    if (!g_syms.qwin_is_visible(cur))
        return NULL;

    QRectPOD hgeo = g_syms.qwin_geometry(cur);
    int hw = hgeo.x2 - hgeo.x1 + 1;
    int hh = hgeo.y2 - hgeo.y1 + 1;
    if (hw < 100 || hh < 100)
        return NULL;
    return cur;
}

static bool lookup_promoted(void* qwin, int* orig_flags_out) {
    bool found = false;
    pthread_mutex_lock(&g_promo_lock);
    for (size_t i = 0; i < PROMO_RING_CAP; ++i) {
        if (g_promo_ring[i].win == qwin && g_promo_ring[i].promoted) {
            if (orig_flags_out)
                *orig_flags_out = g_promo_ring[i].orig_flags;
            found = true;
            break;
        }
    }
    pthread_mutex_unlock(&g_promo_lock);
    return found;
}

static void set_promoted_entry(void* qwin, int orig_flags, bool promoted) {
    pthread_mutex_lock(&g_promo_lock);
    for (size_t i = 0; i < PROMO_RING_CAP; ++i) {
        if (g_promo_ring[i].win == qwin) {
            g_promo_ring[i].orig_flags = orig_flags;
            g_promo_ring[i].promoted = promoted;
            pthread_mutex_unlock(&g_promo_lock);
            return;
        }
    }
    if (promoted) {
        g_promo_ring[g_promo_next].win = qwin;
        g_promo_ring[g_promo_next].orig_flags = orig_flags;
        g_promo_ring[g_promo_next].promoted = true;
        g_promo_next = (g_promo_next + 1) % PROMO_RING_CAP;
    }
    pthread_mutex_unlock(&g_promo_lock);
}

static void debug_log_popup(const char* action,
                            void* qwin,
                            const char* name,
                            const char* title,
                            int flags,
                            int wtype,
                            int w,
                            int h,
                            void* tparent,
                            void* focus,
                            void* host) {
    if (!env_is_enabled("NADI_WEMEET_POPUP_DEBUG"))
        return;
    fprintf(stderr,
            "[nadi-qt5] %s win=%p name='%s' title='%s' flags=0x%x type=0x%x size=%dx%d tp=%p focus=%p host=%p\n",
            action, qwin, name ? name : "", title ? title : "",
            flags, wtype, w, h, tparent, focus, host);
}

static void maybe_promote_popup(void* qwin) {
    static __thread bool in_promote = false;
    if (!qwin || in_promote || !is_wayland_no_x11() || env_is_enabled("NADI_WEMEET_NO_POPUP_PROMOTE"))
        return;

    ensure_qt_syms();
    if (!g_syms.qwin_parent || !g_syms.qwin_transient_parent || !g_syms.qwin_set_transient_parent
        || !g_syms.qwin_flags || !g_syms.qwin_set_flags || !g_syms.qwin_type
        || !g_syms.qwin_is_visible || !g_syms.qwin_geometry) {
        return;
    }

    if (g_syms.qwin_parent(qwin) != NULL)
        return;

    int flags = g_syms.qwin_flags(qwin);
    int wtype = g_syms.qwin_type(qwin) & 0x000000ff;
    QRectPOD geo = g_syms.qwin_geometry(qwin);
    int w = geo.x2 - geo.x1 + 1;
    int h = geo.y2 - geo.y1 + 1;

    char name[128] = {0};
    char title[128] = {0};
    read_qstring_ascii(qwin, g_syms.qobj_object_name, name, sizeof(name));
    read_qstring_ascii(qwin, g_syms.qwin_title, title, sizeof(title));

    void* tparent = g_syms.qwin_transient_parent(qwin);
    void* focus = g_syms.qapp_focus_window ? g_syms.qapp_focus_window() : NULL;
    void* host = walk_to_visible_host(tparent, qwin);
    if (!host)
        host = walk_to_visible_host(focus, qwin);

    int orig_flags = 0;
    if (lookup_promoted(qwin, &orig_flags)) {
        if (host) {
            if (tparent != host) {
                in_promote = true;
                g_syms.qwin_set_transient_parent(qwin, host);
                in_promote = false;
            }
            debug_log_popup("keep-promoted", qwin, name, title, flags, wtype, w, h, tparent, focus, host);
        } else {
            in_promote = true;
            g_syms.qwin_set_flags(qwin, orig_flags);
            in_promote = false;
            set_promoted_entry(qwin, orig_flags, false);
            debug_log_popup("revert-no-host", qwin, name, title, orig_flags, orig_flags & 0xff, w, h, tparent, focus, NULL);
        }
        return;
    }

    if (wtype == 0x09 /* Qt::Popup */ || wtype == 0x0d /* Qt::ToolTip */) {
        debug_log_popup("skip-already-popup", qwin, name, title, flags, wtype, w, h, tparent, focus, host);
        return;
    }

    bool frameless = (flags & 0x00000800 /* Qt::FramelessWindowHint */) != 0;
    bool bypass = (flags & 0x00000400 /* Qt::X11BypassWindowManagerHint */) != 0;
    if (!frameless && !bypass) {
        debug_log_popup("skip-not-frameless", qwin, name, title, flags, wtype, w, h, tparent, focus, host);
        return;
    }

    if (!host) {
        debug_log_popup("skip-no-host", qwin, name, title, flags, wtype, w, h, tparent, focus, NULL);
        return;
    }

    static const char* const deny_kws[] = {
        "toolbar", "shareborder", "screenshare", "floatbar", "floatvideo",
        "miniwindow", "smallwindow", "mainwindow", "inmeetingmain", "setting",
        "selectshare", "shareselect", "schedule", "joinmeeting", "invite",
        "login", "splash", "webview", "browser", "waitingroom"
    };
    if (contains_any_ci(name, deny_kws, sizeof(deny_kws) / sizeof(deny_kws[0]))
        || contains_any_ci(title, deny_kws, sizeof(deny_kws) / sizeof(deny_kws[0]))) {
        debug_log_popup("skip-denylist", qwin, name, title, flags, wtype, w, h, tparent, focus, host);
        return;
    }

    if (w <= 0 || h <= 0 || w > 560 || h > 560 || (w >= 480 && h <= 180)) {
        debug_log_popup("skip-size", qwin, name, title, flags, wtype, w, h, tparent, focus, host);
        return;
    }

    static const char* const allow_kws[] = {
        "popup", "popover", "leave", "exit", "menu",
        "tips", "toast", "bubble", "tooltip", "dropdown"
    };
    bool has_tool_flag = (wtype == 0x0b /* Qt::Tool */
                          || wtype == 0x0f /* Qt::SplashScreen */
                          || bypass);
    bool has_popup_name = contains_any_ci(name, allow_kws, sizeof(allow_kws) / sizeof(allow_kws[0]));
    bool compact_frameless_dialog = (frameless
                                     && (wtype == 0x03 /* Qt::Dialog */ || wtype == 0x01 /* Qt::Window */)
                                     && title[0] == '\0'
                                     && w <= 460 && h <= 460
                                     && !(w >= 420 && h <= 160));
    if (!has_tool_flag && !has_popup_name && !compact_frameless_dialog) {
        debug_log_popup("skip-no-signal", qwin, name, title, flags, wtype, w, h, tparent, focus, host);
        return;
    }

    static const char* const tooltip_kws[] = {
        "tips", "toast", "tooltip", "hover", "hint"
    };
    bool non_grabbing = ((flags & 0x00200000 /* Qt::WindowDoesNotAcceptFocus */) != 0
                         || (flags & 0x00080000 /* Qt::WindowTransparentForInput */) != 0
                         || contains_any_ci(name, tooltip_kws, sizeof(tooltip_kws) / sizeof(tooltip_kws[0])));
    int target_type = non_grabbing ? 0x0d /* Qt::ToolTip */ : 0x09 /* Qt::Popup */;
    int new_flags = (flags & ~0x000000ff) | target_type;

    in_promote = true;
    if (tparent != host)
        g_syms.qwin_set_transient_parent(qwin, host);
    g_syms.qwin_set_flags(qwin, new_flags);
    in_promote = false;

    set_promoted_entry(qwin, flags, true);
    debug_log_popup(non_grabbing ? "promote->ToolTip" : "promote->Popup",
                    qwin, name, title, new_flags, target_type, w, h, tparent, focus, host);
}

void _ZN15QPlatformWindow11setGeometryERK5QRect(void* self, const QRectPOD* rect) {
    static qpw_set_geometry_fn orig = NULL;
    if (!orig) {
        orig = (qpw_set_geometry_fn)resolve_ver_sym(
            RTLD_NEXT, "_ZN15QPlatformWindow11setGeometryERK5QRect", "Qt_5_PRIVATE_API");
    }
    if (!orig)
        return;

    if (!rect || !is_wayland_no_x11() || (rect->x1 == 0 && rect->y1 == 0)) {
        orig(self, rect);
        return;
    }

    ensure_qt_syms();

    if (g_syms.qpw_parent && g_syms.qpw_window && g_syms.qwin_transient_parent && g_syms.qwin_type) {
        void* parent = g_syms.qpw_parent(self);
        void* qwin = g_syms.qpw_window(self);
        void* tparent = qwin ? g_syms.qwin_transient_parent(qwin) : NULL;
        int wtype = qwin ? (g_syms.qwin_type(qwin) & 0x000000ff) : 0;
        int flags = (qwin && g_syms.qwin_flags) ? g_syms.qwin_flags(qwin) : 0;
        bool is_popup_or_tool = (wtype == 0x09 /* Qt::Popup */
                                 || wtype == 0x0b /* Qt::Tool */
                                 || wtype == 0x0d /* Qt::ToolTip */);
        if (!parent && !tparent && !is_popup_or_tool && !rect_is_compact_frameless_popup(flags, rect)) {
            QRectPOD normalized = {0, 0, rect->x2 - rect->x1, rect->y2 - rect->y1};
            orig(self, &normalized);
            return;
        }
    }

    orig(self, rect);
}

void _ZN14QWindowPrivate10setVisibleEb(void* self, bool visible) {
    static qwin_set_visible_fn orig = NULL;
    if (!orig) {
        orig = (qwin_set_visible_fn)resolve_ver_sym(
            RTLD_NEXT, "_ZN14QWindowPrivate10setVisibleEb", "Qt_5_PRIVATE_API");
    }
    if (!orig)
        return;

    if (visible && self) {
        void* qwin = *(void**)((char*)self + 8);
        maybe_promote_popup(qwin);
    }
    orig(self, visible);
}

void _ZN7QWindow10setVisibleEb(void* self, bool visible) {
    static qwin_set_visible_fn orig = NULL;
    if (!orig) {
        orig = (qwin_set_visible_fn)resolve_ver_sym(
            RTLD_NEXT, "_ZN7QWindow10setVisibleEb", "Qt_5");
    }
    if (!orig)
        return;

    if (visible && self)
        maybe_promote_popup(self);
    orig(self, visible);
}
