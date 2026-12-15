#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/shape.h>
#include <X11/extensions/XShm.h>
#include <X11/extensions/Xinerama.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/Xdamage.h>
#include <X11/extensions/Xcomposite.h>
#include <dlfcn.h>
#include <openssl/ssl.h>
#include <pulse/pulseaudio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/*
 * Nadi OS runtime compatibility hook for Tencent Meeting (wemeet).
 * 1. Prevents SIGSEGV when wemeet passes a NULL Display* or Qt5 Wayland's
 *    wl_display* (returned by bundled libQt5X11Extras QX11Info::display())
 *    into raw Xlib / X11-extension APIs on pure Wayland. Never dereferences
 *    or mutates Display* in Wayland mode.
 * 2. Marks PipeWire / virtual PulseAudio sinks with PA_SINK_HARDWARE using
 *    thread-safe per-call heap-allocated callback wrappers.
 * 3. Provides OpenSSL 3 SSL_get_peer_certificate & Qt5 ABI stubs.
 */

void _ZN7QWidget16setPaintsEnabledEb(void) {}

#ifdef SSL_get_peer_certificate
#undef SSL_get_peer_certificate
#endif

X509* SSL_get_peer_certificate(const SSL* s) {
    return SSL_get1_peer_certificate(s);
}

static bool is_wayland_no_x11(void) {
    const char* disp = getenv("DISPLAY");
    if (!disp || disp[0] == '\0')
        return true;
    const char* qpa = getenv("QT_QPA_PLATFORM");
    if (qpa && strncmp(qpa, "wayland", 7) == 0)
        return true;
    return false;
}

static bool is_wayland_or_null(const Display* dpy) {
    return !dpy || is_wayland_no_x11();
}

#define RESOLVE_ORIG(type, name) \
    static type orig = NULL; \
    if (!orig) \
        orig = (type)dlsym(RTLD_NEXT, name);

/* ---- Core X11 guards ---- */

typedef Display* (*x_open_display_fn)(_Xconst char*);
Display* XOpenDisplay(_Xconst char* display_name) {
    if (is_wayland_no_x11())
        return NULL;
    RESOLVE_ORIG(x_open_display_fn, "XOpenDisplay");
    return orig ? orig(display_name) : NULL;
}

typedef int (*x_close_display_fn)(Display*);
int XCloseDisplay(Display* dpy) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_close_display_fn, "XCloseDisplay");
    return orig ? orig(dpy) : 0;
}

typedef char* (*x_display_name_fn)(_Xconst char*);
char* XDisplayName(_Xconst char* string) {
    if (is_wayland_no_x11())
        return (char*)"";
    RESOLVE_ORIG(x_display_name_fn, "XDisplayName");
    return orig ? orig(string) : (char*)"";
}

typedef char* (*x_display_string_fn)(Display*);
char* XDisplayString(Display* dpy) {
    if (is_wayland_or_null(dpy))
        return (char*)"";
    RESOLVE_ORIG(x_display_string_fn, "XDisplayString");
    return orig ? orig(dpy) : (char*)"";
}

typedef Window (*x_default_root_window_fn)(Display*);
Window XDefaultRootWindow(Display* dpy) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(x_default_root_window_fn, "XDefaultRootWindow");
    return orig ? orig(dpy) : None;
}

typedef Window (*x_root_window_fn)(Display*, int);
Window XRootWindow(Display* dpy, int screen_number) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(x_root_window_fn, "XRootWindow");
    return orig ? orig(dpy, screen_number) : None;
}

typedef int (*x_default_screen_fn)(Display*);
int XDefaultScreen(Display* dpy) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_default_screen_fn, "XDefaultScreen");
    return orig ? orig(dpy) : 0;
}

typedef int (*x_screen_count_fn)(Display*);
int XScreenCount(Display* dpy) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_screen_count_fn, "XScreenCount");
    return orig ? orig(dpy) : 0;
}

typedef int (*x_screen_number_of_screen_fn)(Screen*);
int XScreenNumberOfScreen(Screen* screen) {
    if (!screen || is_wayland_no_x11())
        return 0;
    RESOLVE_ORIG(x_screen_number_of_screen_fn, "XScreenNumberOfScreen");
    return orig ? orig(screen) : 0;
}

typedef int (*x_flush_fn)(Display*);
int XFlush(Display* dpy) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_flush_fn, "XFlush");
    return orig ? orig(dpy) : 0;
}

typedef int (*x_sync_fn)(Display*, Bool);
int XSync(Display* dpy, Bool discard) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_sync_fn, "XSync");
    return orig ? orig(dpy, discard) : 0;
}

typedef Atom (*x_intern_atom_fn)(Display*, _Xconst char*, Bool);
Atom XInternAtom(Display* dpy, _Xconst char* atom_name, Bool only_if_exists) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(x_intern_atom_fn, "XInternAtom");
    return orig ? orig(dpy, atom_name, only_if_exists) : None;
}

typedef Status (*x_send_event_fn)(Display*, Window, Bool, long, XEvent*);
Status XSendEvent(Display* dpy, Window w, Bool propagate, long event_mask, XEvent* event_send) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_send_event_fn, "XSendEvent");
    return orig ? orig(dpy, w, propagate, event_mask, event_send) : 0;
}

typedef int (*x_change_property_fn)(Display*, Window, Atom, Atom, int, int, _Xconst unsigned char*, int);
int XChangeProperty(Display* dpy, Window w, Atom property, Atom type, int format, int mode, _Xconst unsigned char* data, int nelements) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_change_property_fn, "XChangeProperty");
    return orig ? orig(dpy, w, property, type, format, mode, data, nelements) : 0;
}

typedef int (*x_get_window_prop_fn)(Display*, Window, Atom, long, long, Bool, Atom, Atom*, int*, unsigned long*, unsigned long*, unsigned char**);
int XGetWindowProperty(
    Display* dpy, Window w, Atom property, long long_offset, long long_length,
    Bool del, Atom req_type, Atom* actual_type_return, int* actual_format_return,
    unsigned long* nitems_return, unsigned long* bytes_after_return, unsigned char** prop_return) {
    if (is_wayland_or_null(dpy)) {
        if (actual_type_return) *actual_type_return = None;
        if (actual_format_return) *actual_format_return = 0;
        if (nitems_return) *nitems_return = 0;
        if (bytes_after_return) *bytes_after_return = 0;
        if (prop_return) *prop_return = NULL;
        return BadWindow;
    }
    RESOLVE_ORIG(x_get_window_prop_fn, "XGetWindowProperty");
    if (!orig) {
        if (actual_type_return) *actual_type_return = None;
        if (actual_format_return) *actual_format_return = 0;
        if (nitems_return) *nitems_return = 0;
        if (bytes_after_return) *bytes_after_return = 0;
        if (prop_return) *prop_return = NULL;
        return BadWindow;
    }
    return orig(dpy, w, property, long_offset, long_length, del, req_type,
                actual_type_return, actual_format_return, nitems_return, bytes_after_return, prop_return);
}

typedef Status (*x_get_window_attrs_fn)(Display*, Window, XWindowAttributes*);
Status XGetWindowAttributes(Display* dpy, Window w, XWindowAttributes* window_attributes_return) {
    if (is_wayland_or_null(dpy)) {
        if (window_attributes_return)
            memset(window_attributes_return, 0, sizeof(*window_attributes_return));
        return 0;
    }
    RESOLVE_ORIG(x_get_window_attrs_fn, "XGetWindowAttributes");
    return orig ? orig(dpy, w, window_attributes_return) : 0;
}

typedef Status (*x_get_geometry_fn)(Display*, Drawable, Window*, int*, int*, unsigned int*, unsigned int*, unsigned int*, unsigned int*);
Status XGetGeometry(
    Display* dpy, Drawable d, Window* root_return, int* x_return, int* y_return,
    unsigned int* width_return, unsigned int* height_return,
    unsigned int* border_width_return, unsigned int* depth_return) {
    if (is_wayland_or_null(dpy)) {
        if (root_return) *root_return = None;
        if (x_return) *x_return = 0;
        if (y_return) *y_return = 0;
        if (width_return) *width_return = 0;
        if (height_return) *height_return = 0;
        if (border_width_return) *border_width_return = 0;
        if (depth_return) *depth_return = 0;
        return 0;
    }
    RESOLVE_ORIG(x_get_geometry_fn, "XGetGeometry");
    return orig ? orig(dpy, d, root_return, x_return, y_return, width_return, height_return, border_width_return, depth_return) : 0;
}

typedef Status (*x_get_wm_name_fn)(Display*, Window, XTextProperty*);
Status XGetWMName(Display* dpy, Window w, XTextProperty* text_prop_return) {
    if (is_wayland_or_null(dpy)) {
        if (text_prop_return)
            memset(text_prop_return, 0, sizeof(*text_prop_return));
        return 0;
    }
    RESOLVE_ORIG(x_get_wm_name_fn, "XGetWMName");
    return orig ? orig(dpy, w, text_prop_return) : 0;
}

typedef XImage* (*x_get_image_fn)(Display*, Drawable, int, int, unsigned int, unsigned int, unsigned long, int);
XImage* XGetImage(Display* dpy, Drawable d, int x, int y, unsigned int width, unsigned int height, unsigned long plane_mask, int format) {
    if (is_wayland_or_null(dpy))
        return NULL;
    RESOLVE_ORIG(x_get_image_fn, "XGetImage");
    return orig ? orig(dpy, d, x, y, width, height, plane_mask, format) : NULL;
}

typedef int (*x_copy_area_fn)(Display*, Drawable, Drawable, GC, int, int, unsigned int, unsigned int, int, int);
int XCopyArea(Display* dpy, Drawable src, Drawable dest, GC gc, int src_x, int src_y, unsigned int width, unsigned int height, int dest_x, int dest_y) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_copy_area_fn, "XCopyArea");
    return orig ? orig(dpy, src, dest, gc, src_x, src_y, width, height, dest_x, dest_y) : 0;
}

typedef GC (*x_create_gc_fn)(Display*, Drawable, unsigned long, XGCValues*);
GC XCreateGC(Display* dpy, Drawable d, unsigned long valuemask, XGCValues* values) {
    if (is_wayland_or_null(dpy))
        return NULL;
    RESOLVE_ORIG(x_create_gc_fn, "XCreateGC");
    return orig ? orig(dpy, d, valuemask, values) : NULL;
}

typedef int (*x_free_gc_fn)(Display*, GC);
int XFreeGC(Display* dpy, GC gc) {
    if (is_wayland_or_null(dpy) || !gc)
        return 0;
    RESOLVE_ORIG(x_free_gc_fn, "XFreeGC");
    return orig ? orig(dpy, gc) : 0;
}

typedef int (*x_free_pixmap_fn)(Display*, Pixmap);
int XFreePixmap(Display* dpy, Pixmap pixmap) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_free_pixmap_fn, "XFreePixmap");
    return orig ? orig(dpy, pixmap) : 0;
}

typedef Cursor (*x_create_font_cursor_fn)(Display*, unsigned int);
Cursor XCreateFontCursor(Display* dpy, unsigned int shape) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(x_create_font_cursor_fn, "XCreateFontCursor");
    return orig ? orig(dpy, shape) : None;
}

typedef int (*x_define_cursor_fn)(Display*, Window, Cursor);
int XDefineCursor(Display* dpy, Window w, Cursor cursor) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_define_cursor_fn, "XDefineCursor");
    return orig ? orig(dpy, w, cursor) : 0;
}

typedef int (*x_undefine_cursor_fn)(Display*, Window);
int XUndefineCursor(Display* dpy, Window w) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_undefine_cursor_fn, "XUndefineCursor");
    return orig ? orig(dpy, w) : 0;
}

typedef int (*x_ungrab_pointer_fn)(Display*, Time);
int XUngrabPointer(Display* dpy, Time time) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_ungrab_pointer_fn, "XUngrabPointer");
    return orig ? orig(dpy, time) : 0;
}

typedef int (*x_set_input_focus_fn)(Display*, Window, int, Time);
int XSetInputFocus(Display* dpy, Window focus, int revert_to, Time time) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_set_input_focus_fn, "XSetInputFocus");
    return orig ? orig(dpy, focus, revert_to, time) : 0;
}

typedef int (*x_get_input_focus_fn)(Display*, Window*, int*);
int XGetInputFocus(Display* dpy, Window* focus_return, int* revert_to_return) {
    if (is_wayland_or_null(dpy)) {
        if (focus_return) *focus_return = None;
        if (revert_to_return) *revert_to_return = RevertToNone;
        return 1;
    }
    RESOLVE_ORIG(x_get_input_focus_fn, "XGetInputFocus");
    return orig ? orig(dpy, focus_return, revert_to_return) : 1;
}

typedef void (*x_set_wm_normal_hints_fn)(Display*, Window, XSizeHints*);
void XSetWMNormalHints(Display* dpy, Window w, XSizeHints* hints) {
    if (is_wayland_or_null(dpy))
        return;
    RESOLVE_ORIG(x_set_wm_normal_hints_fn, "XSetWMNormalHints");
    if (orig)
        orig(dpy, w, hints);
}

typedef int (*x_map_window_fn)(Display*, Window);
int XMapWindow(Display* dpy, Window w) {
    if (is_wayland_or_null(dpy))
        return 1;
    RESOLVE_ORIG(x_map_window_fn, "XMapWindow");
    return orig ? orig(dpy, w) : 1;
}

typedef Status (*x_iconify_window_fn)(Display*, Window, int);
Status XIconifyWindow(Display* dpy, Window w, int screen_number) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_iconify_window_fn, "XIconifyWindow");
    return orig ? orig(dpy, w, screen_number) : 0;
}

typedef int (*x_select_input_fn)(Display*, Window, long);
int XSelectInput(Display* dpy, Window w, long event_mask) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_select_input_fn, "XSelectInput");
    return orig ? orig(dpy, w, event_mask) : 0;
}

typedef int (*x_raise_window_fn)(Display*, Window);
int XRaiseWindow(Display* dpy, Window w) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_raise_window_fn, "XRaiseWindow");
    return orig ? orig(dpy, w) : 0;
}

typedef int (*x_move_window_fn)(Display*, Window, int, int);
int XMoveWindow(Display* dpy, Window w, int x, int y) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_move_window_fn, "XMoveWindow");
    return orig ? orig(dpy, w, x, y) : 0;
}

typedef int (*x_resize_window_fn)(Display*, Window, unsigned int, unsigned int);
int XResizeWindow(Display* dpy, Window w, unsigned int width, unsigned int height) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_resize_window_fn, "XResizeWindow");
    return orig ? orig(dpy, w, width, height) : 0;
}

typedef int (*x_move_resize_window_fn)(Display*, Window, int, int, unsigned int, unsigned int);
int XMoveResizeWindow(Display* dpy, Window w, int x, int y, unsigned int width, unsigned int height) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_move_resize_window_fn, "XMoveResizeWindow");
    return orig ? orig(dpy, w, x, y, width, height) : 0;
}

typedef Window (*x_create_simple_window_fn)(Display*, Window, int, int, unsigned int, unsigned int, unsigned int, unsigned long, unsigned long);
Window XCreateSimpleWindow(Display* dpy, Window parent, int x, int y, unsigned int width, unsigned int height, unsigned int border_width, unsigned long border, unsigned long background) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(x_create_simple_window_fn, "XCreateSimpleWindow");
    return orig ? orig(dpy, parent, x, y, width, height, border_width, border, background) : None;
}

typedef Window (*x_create_window_fn)(Display*, Window, int, int, unsigned int, unsigned int, unsigned int, int, unsigned int, Visual*, unsigned long, XSetWindowAttributes*);
Window XCreateWindow(Display* dpy, Window parent, int x, int y, unsigned int width, unsigned int height, unsigned int border_width, int depth, unsigned int clazz, Visual* visual, unsigned long valuemask, XSetWindowAttributes* attributes) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(x_create_window_fn, "XCreateWindow");
    return orig ? orig(dpy, parent, x, y, width, height, border_width, depth, clazz, visual, valuemask, attributes) : None;
}

typedef int (*x_destroy_window_fn)(Display*, Window);
int XDestroyWindow(Display* dpy, Window w) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_destroy_window_fn, "XDestroyWindow");
    return orig ? orig(dpy, w) : 0;
}

typedef Window (*x_get_selection_owner_fn)(Display*, Atom);
Window XGetSelectionOwner(Display* dpy, Atom selection) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(x_get_selection_owner_fn, "XGetSelectionOwner");
    return orig ? orig(dpy, selection) : None;
}

typedef int (*x_set_selection_owner_fn)(Display*, Atom, Window, Time);
int XSetSelectionOwner(Display* dpy, Atom selection, Window owner, Time time) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_set_selection_owner_fn, "XSetSelectionOwner");
    return orig ? orig(dpy, selection, owner, time) : 0;
}

typedef int (*x_next_event_fn)(Display*, XEvent*);
int XNextEvent(Display* dpy, XEvent* event_return) {
    if (is_wayland_or_null(dpy)) {
        if (event_return)
            memset(event_return, 0, sizeof(*event_return));
        usleep(50000);
        return 0;
    }
    RESOLVE_ORIG(x_next_event_fn, "XNextEvent");
    return orig ? orig(dpy, event_return) : 0;
}

typedef int (*x_pending_fn)(Display*);
int XPending(Display* dpy) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_pending_fn, "XPending");
    return orig ? orig(dpy) : 0;
}

typedef Bool (*x_query_pointer_fn)(Display*, Window, Window*, Window*, int*, int*, int*, int*, unsigned int*);
Bool XQueryPointer(Display* dpy, Window w, Window* root_return, Window* child_return, int* root_x_return, int* root_y_return, int* win_x_return, int* win_y_return, unsigned int* mask_return) {
    if (is_wayland_or_null(dpy)) {
        if (root_return) *root_return = None;
        if (child_return) *child_return = None;
        if (root_x_return) *root_x_return = 0;
        if (root_y_return) *root_y_return = 0;
        if (win_x_return) *win_x_return = 0;
        if (win_y_return) *win_y_return = 0;
        if (mask_return) *mask_return = 0;
        return False;
    }
    RESOLVE_ORIG(x_query_pointer_fn, "XQueryPointer");
    return orig ? orig(dpy, w, root_return, child_return, root_x_return, root_y_return, win_x_return, win_y_return, mask_return) : False;
}

typedef Bool (*x_translate_coords_fn)(Display*, Window, Window, int, int, int*, int*, Window*);
Bool XTranslateCoordinates(Display* dpy, Window src_w, Window dest_w, int src_x, int src_y, int* dest_x_return, int* dest_y_return, Window* child_return) {
    if (is_wayland_or_null(dpy)) {
        if (dest_x_return) *dest_x_return = 0;
        if (dest_y_return) *dest_y_return = 0;
        if (child_return) *child_return = None;
        return False;
    }
    RESOLVE_ORIG(x_translate_coords_fn, "XTranslateCoordinates");
    return orig ? orig(dpy, src_w, dest_w, src_x, src_y, dest_x_return, dest_y_return, child_return) : False;
}

typedef void (*x_lock_display_fn)(Display*);
void XLockDisplay(Display* dpy) {
    if (is_wayland_or_null(dpy))
        return;
    RESOLVE_ORIG(x_lock_display_fn, "XLockDisplay");
    if (orig)
        orig(dpy);
}

typedef void (*x_unlock_display_fn)(Display*);
void XUnlockDisplay(Display* dpy) {
    if (is_wayland_or_null(dpy))
        return;
    RESOLVE_ORIG(x_unlock_display_fn, "XUnlockDisplay");
    if (orig)
        orig(dpy);
}

typedef int (*x_free_fn)(void*);
int XFree(void* data) {
    if (!data)
        return 1;
    if (is_wayland_no_x11()) {
        free(data);
        return 1;
    }
    RESOLVE_ORIG(x_free_fn, "XFree");
    return orig ? orig(data) : 1;
}

typedef XVisualInfo* (*x_get_visual_info_fn)(Display*, long, XVisualInfo*, int*);
XVisualInfo* XGetVisualInfo(Display* dpy, long vinfo_mask, XVisualInfo* vinfo_template, int* nitems_return) {
    if (is_wayland_or_null(dpy)) {
        if (nitems_return) *nitems_return = 0;
        return NULL;
    }
    RESOLVE_ORIG(x_get_visual_info_fn, "XGetVisualInfo");
    return orig ? orig(dpy, vinfo_mask, vinfo_template, nitems_return) : NULL;
}

typedef Colormap (*x_create_colormap_fn)(Display*, Window, Visual*, int);
Colormap XCreateColormap(Display* dpy, Window w, Visual* visual, int alloc) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(x_create_colormap_fn, "XCreateColormap");
    return orig ? orig(dpy, w, visual, alloc) : None;
}

typedef int (*x_free_colormap_fn)(Display*, Colormap);
int XFreeColormap(Display* dpy, Colormap colormap) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_free_colormap_fn, "XFreeColormap");
    return orig ? orig(dpy, colormap) : 0;
}

/* ---- XShape guard ---- */

typedef void (*x_shape_combine_rects_fn)(Display*, Window, int, int, int, XRectangle*, int, int, int);
void XShapeCombineRectangles(Display* dpy, Window dest, int dest_kind, int x_off, int y_off, XRectangle* rectangles, int n_rects, int op, int ordering) {
    if (is_wayland_or_null(dpy))
        return;
    RESOLVE_ORIG(x_shape_combine_rects_fn, "XShapeCombineRectangles");
    if (orig)
        orig(dpy, dest, dest_kind, x_off, y_off, rectangles, n_rects, op, ordering);
}

/* ---- XShm guards ---- */

typedef Bool (*x_shm_query_version_fn)(Display*, int*, int*, Bool*);
Bool XShmQueryVersion(Display* dpy, int* majorVersion, int* minorVersion, Bool* sharedPixmaps) {
    if (is_wayland_or_null(dpy)) {
        if (majorVersion) *majorVersion = 0;
        if (minorVersion) *minorVersion = 0;
        if (sharedPixmaps) *sharedPixmaps = False;
        return False;
    }
    RESOLVE_ORIG(x_shm_query_version_fn, "XShmQueryVersion");
    return orig ? orig(dpy, majorVersion, minorVersion, sharedPixmaps) : False;
}

typedef int (*x_shm_pixmap_format_fn)(Display*);
int XShmPixmapFormat(Display* dpy) {
    if (is_wayland_or_null(dpy))
        return 0;
    RESOLVE_ORIG(x_shm_pixmap_format_fn, "XShmPixmapFormat");
    return orig ? orig(dpy) : 0;
}

typedef Bool (*x_shm_attach_fn)(Display*, XShmSegmentInfo*);
Bool XShmAttach(Display* dpy, XShmSegmentInfo* shminfo) {
    if (is_wayland_or_null(dpy))
        return False;
    RESOLVE_ORIG(x_shm_attach_fn, "XShmAttach");
    return orig ? orig(dpy, shminfo) : False;
}

typedef Bool (*x_shm_detach_fn)(Display*, XShmSegmentInfo*);
Bool XShmDetach(Display* dpy, XShmSegmentInfo* shminfo) {
    if (is_wayland_or_null(dpy))
        return False;
    RESOLVE_ORIG(x_shm_detach_fn, "XShmDetach");
    return orig ? orig(dpy, shminfo) : False;
}

typedef XImage* (*x_shm_create_image_fn)(Display*, Visual*, unsigned int, int, char*, XShmSegmentInfo*, unsigned int, unsigned int);
XImage* XShmCreateImage(Display* dpy, Visual* visual, unsigned int depth, int format, char* data, XShmSegmentInfo* shminfo, unsigned int width, unsigned int height) {
    if (is_wayland_or_null(dpy))
        return NULL;
    RESOLVE_ORIG(x_shm_create_image_fn, "XShmCreateImage");
    return orig ? orig(dpy, visual, depth, format, data, shminfo, width, height) : NULL;
}

typedef Pixmap (*x_shm_create_pixmap_fn)(Display*, Drawable, char*, XShmSegmentInfo*, unsigned int, unsigned int, unsigned int);
Pixmap XShmCreatePixmap(Display* dpy, Drawable d, char* data, XShmSegmentInfo* shminfo, unsigned int width, unsigned int height, unsigned int depth) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(x_shm_create_pixmap_fn, "XShmCreatePixmap");
    return orig ? orig(dpy, d, data, shminfo, width, height, depth) : None;
}

typedef Bool (*x_shm_get_image_fn)(Display*, Drawable, XImage*, int, int, unsigned long);
Bool XShmGetImage(Display* dpy, Drawable d, XImage* image, int x, int y, unsigned long plane_mask) {
    if (is_wayland_or_null(dpy))
        return False;
    RESOLVE_ORIG(x_shm_get_image_fn, "XShmGetImage");
    return orig ? orig(dpy, d, image, x, y, plane_mask) : False;
}

/* ---- Xinerama guards ---- */

typedef XineramaScreenInfo* (*xinerama_query_screens_fn)(Display*, int*);
XineramaScreenInfo* XineramaQueryScreens(Display* dpy, int* number) {
    if (is_wayland_or_null(dpy)) {
        if (number) *number = 0;
        return NULL;
    }
    RESOLVE_ORIG(xinerama_query_screens_fn, "XineramaQueryScreens");
    return orig ? orig(dpy, number) : NULL;
}

/* ---- XRandR guards ---- */

typedef Bool (*xrr_query_extension_fn)(Display*, int*, int*);
Bool XRRQueryExtension(Display* dpy, int* event_base_return, int* error_base_return) {
    if (is_wayland_or_null(dpy)) {
        if (event_base_return) *event_base_return = 0;
        if (error_base_return) *error_base_return = 0;
        return False;
    }
    RESOLVE_ORIG(xrr_query_extension_fn, "XRRQueryExtension");
    return orig ? orig(dpy, event_base_return, error_base_return) : False;
}

typedef Status (*xrr_query_version_fn)(Display*, int*, int*);
Status XRRQueryVersion(Display* dpy, int* major_version_return, int* minor_version_return) {
    if (is_wayland_or_null(dpy)) {
        if (major_version_return) *major_version_return = 0;
        if (minor_version_return) *minor_version_return = 0;
        return 0;
    }
    RESOLVE_ORIG(xrr_query_version_fn, "XRRQueryVersion");
    return orig ? orig(dpy, major_version_return, minor_version_return) : 0;
}

typedef void (*xrr_select_input_fn)(Display*, Window, int);
void XRRSelectInput(Display* dpy, Window window, int mask) {
    if (is_wayland_or_null(dpy))
        return;
    RESOLVE_ORIG(xrr_select_input_fn, "XRRSelectInput");
    if (orig)
        orig(dpy, window, mask);
}

/* ---- XFixes guards ---- */

typedef Bool (*xfixes_query_extension_fn)(Display*, int*, int*);
Bool XFixesQueryExtension(Display* dpy, int* event_base_return, int* error_base_return) {
    if (is_wayland_or_null(dpy)) {
        if (event_base_return) *event_base_return = 0;
        if (error_base_return) *error_base_return = 0;
        return False;
    }
    RESOLVE_ORIG(xfixes_query_extension_fn, "XFixesQueryExtension");
    return orig ? orig(dpy, event_base_return, error_base_return) : False;
}

typedef XserverRegion (*xfixes_create_region_fn)(Display*, XRectangle*, int);
XserverRegion XFixesCreateRegion(Display* dpy, XRectangle* rectangles, int nrectangles) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(xfixes_create_region_fn, "XFixesCreateRegion");
    return orig ? orig(dpy, rectangles, nrectangles) : None;
}

typedef void (*xfixes_destroy_region_fn)(Display*, XserverRegion);
void XFixesDestroyRegion(Display* dpy, XserverRegion region) {
    if (is_wayland_or_null(dpy))
        return;
    RESOLVE_ORIG(xfixes_destroy_region_fn, "XFixesDestroyRegion");
    if (orig)
        orig(dpy, region);
}

typedef XRectangle* (*xfixes_fetch_region_and_bounds_fn)(Display*, XserverRegion, int*, XRectangle*);
XRectangle* XFixesFetchRegionAndBounds(Display* dpy, XserverRegion region, int* nrectanglesRet, XRectangle* bounds) {
    if (is_wayland_or_null(dpy)) {
        if (nrectanglesRet) *nrectanglesRet = 0;
        if (bounds) memset(bounds, 0, sizeof(*bounds));
        return NULL;
    }
    RESOLVE_ORIG(xfixes_fetch_region_and_bounds_fn, "XFixesFetchRegionAndBounds");
    return orig ? orig(dpy, region, nrectanglesRet, bounds) : NULL;
}

typedef XFixesCursorImage* (*xfixes_get_cursor_image_fn)(Display*);
XFixesCursorImage* XFixesGetCursorImage(Display* dpy) {
    if (is_wayland_or_null(dpy))
        return NULL;
    RESOLVE_ORIG(xfixes_get_cursor_image_fn, "XFixesGetCursorImage");
    return orig ? orig(dpy) : NULL;
}

typedef void (*xfixes_select_cursor_input_fn)(Display*, Window, unsigned long);
void XFixesSelectCursorInput(Display* dpy, Window win, unsigned long eventMask) {
    if (is_wayland_or_null(dpy))
        return;
    RESOLVE_ORIG(xfixes_select_cursor_input_fn, "XFixesSelectCursorInput");
    if (orig)
        orig(dpy, win, eventMask);
}

/* ---- XDamage guards ---- */

typedef Bool (*xdamage_query_extension_fn)(Display*, int*, int*);
Bool XDamageQueryExtension(Display* dpy, int* event_base_return, int* error_base_return) {
    if (is_wayland_or_null(dpy)) {
        if (event_base_return) *event_base_return = 0;
        if (error_base_return) *error_base_return = 0;
        return False;
    }
    RESOLVE_ORIG(xdamage_query_extension_fn, "XDamageQueryExtension");
    return orig ? orig(dpy, event_base_return, error_base_return) : False;
}

typedef Damage (*xdamage_create_fn)(Display*, Drawable, int);
Damage XDamageCreate(Display* dpy, Drawable drawable, int level) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(xdamage_create_fn, "XDamageCreate");
    return orig ? orig(dpy, drawable, level) : None;
}

typedef void (*xdamage_destroy_fn)(Display*, Damage);
void XDamageDestroy(Display* dpy, Damage damage) {
    if (is_wayland_or_null(dpy))
        return;
    RESOLVE_ORIG(xdamage_destroy_fn, "XDamageDestroy");
    if (orig)
        orig(dpy, damage);
}

typedef void (*xdamage_subtract_fn)(Display*, Damage, XserverRegion, XserverRegion);
void XDamageSubtract(Display* dpy, Damage damage, XserverRegion repair, XserverRegion parts) {
    if (is_wayland_or_null(dpy))
        return;
    RESOLVE_ORIG(xdamage_subtract_fn, "XDamageSubtract");
    if (orig)
        orig(dpy, damage, repair, parts);
}

/* ---- XComposite guards ---- */

typedef Bool (*xcomposite_query_extension_fn)(Display*, int*, int*);
Bool XCompositeQueryExtension(Display* dpy, int* event_base_return, int* error_base_return) {
    if (is_wayland_or_null(dpy)) {
        if (event_base_return) *event_base_return = 0;
        if (error_base_return) *error_base_return = 0;
        return False;
    }
    RESOLVE_ORIG(xcomposite_query_extension_fn, "XCompositeQueryExtension");
    return orig ? orig(dpy, event_base_return, error_base_return) : False;
}

typedef void (*xcomposite_redirect_window_fn)(Display*, Window, int);
void XCompositeRedirectWindow(Display* dpy, Window window, int update) {
    if (is_wayland_or_null(dpy))
        return;
    RESOLVE_ORIG(xcomposite_redirect_window_fn, "XCompositeRedirectWindow");
    if (orig)
        orig(dpy, window, update);
}

typedef void (*xcomposite_unredirect_window_fn)(Display*, Window, int);
void XCompositeUnredirectWindow(Display* dpy, Window window, int update) {
    if (is_wayland_or_null(dpy))
        return;
    RESOLVE_ORIG(xcomposite_unredirect_window_fn, "XCompositeUnredirectWindow");
    if (orig)
        orig(dpy, window, update);
}

typedef Pixmap (*xcomposite_name_window_pixmap_fn)(Display*, Window);
Pixmap XCompositeNameWindowPixmap(Display* dpy, Window window) {
    if (is_wayland_or_null(dpy))
        return None;
    RESOLVE_ORIG(xcomposite_name_window_pixmap_fn, "XCompositeNameWindowPixmap");
    return orig ? orig(dpy, window) : None;
}

/* ---- PulseAudio hardware sink flag shim ---- */

typedef pa_operation* (*pa_get_sink_by_name_fn)(
    pa_context* c, const char* name, pa_sink_info_cb_t cb, void* userdata);
typedef pa_operation* (*pa_get_sink_by_index_fn)(
    pa_context* c, uint32_t idx, pa_sink_info_cb_t cb, void* userdata);
typedef pa_operation* (*pa_get_sink_list_fn)(
    pa_context* c, pa_sink_info_cb_t cb, void* userdata);

struct sink_cb_wrap {
    pa_sink_info_cb_t orig_cb;
    void* orig_userdata;
};

static void on_sink_info_trampoline(pa_context* c, const pa_sink_info* i, int eol, void* userdata) {
    struct sink_cb_wrap* w = (struct sink_cb_wrap*)userdata;
    if (!w)
        return;
    pa_sink_info_cb_t cb = w->orig_cb;
    void* ud = w->orig_userdata;
    if (cb) {
        if (i && !(i->flags & PA_SINK_HARDWARE)) {
            pa_sink_info copy = *i;
            copy.flags = (pa_sink_flags_t)(copy.flags | PA_SINK_HARDWARE);
            cb(c, &copy, eol, ud);
        } else {
            cb(c, i, eol, ud);
        }
    }
    if (eol != 0)
        free(w);
}

static struct sink_cb_wrap* alloc_sink_wrap(pa_sink_info_cb_t cb, void* userdata) {
    struct sink_cb_wrap* w = (struct sink_cb_wrap*)malloc(sizeof(struct sink_cb_wrap));
    if (w) {
        w->orig_cb = cb;
        w->orig_userdata = userdata;
    }
    return w;
}

pa_operation* pa_context_get_sink_info_by_name(
    pa_context* c, const char* name, pa_sink_info_cb_t cb, void* userdata) {
    RESOLVE_ORIG(pa_get_sink_by_name_fn, "pa_context_get_sink_info_by_name");
    if (!orig)
        return NULL;
    struct sink_cb_wrap* w = alloc_sink_wrap(cb, userdata);
    if (!w)
        return orig(c, name, cb, userdata);
    pa_operation* op = orig(c, name, on_sink_info_trampoline, w);
    if (!op)
        free(w);
    return op;
}

pa_operation* pa_context_get_sink_info_by_index(
    pa_context* c, uint32_t idx, pa_sink_info_cb_t cb, void* userdata) {
    RESOLVE_ORIG(pa_get_sink_by_index_fn, "pa_context_get_sink_info_by_index");
    if (!orig)
        return NULL;
    struct sink_cb_wrap* w = alloc_sink_wrap(cb, userdata);
    if (!w)
        return orig(c, idx, cb, userdata);
    pa_operation* op = orig(c, idx, on_sink_info_trampoline, w);
    if (!op)
        free(w);
    return op;
}

pa_operation* pa_context_get_sink_info_list(
    pa_context* c, pa_sink_info_cb_t cb, void* userdata) {
    RESOLVE_ORIG(pa_get_sink_list_fn, "pa_context_get_sink_info_list");
    if (!orig)
        return NULL;
    struct sink_cb_wrap* w = alloc_sink_wrap(cb, userdata);
    if (!w)
        return orig(c, cb, userdata);
    pa_operation* op = orig(c, on_sink_info_trampoline, w);
    if (!op)
        free(w);
    return op;
}

/* Disable Linux in-meeting bullet window capability check as belt-and-suspenders
 * alongside the libwemeet_app_sdk.so manifest patch. */
_Bool _ZN4util9app_linux22SupportInMeetingBulletEv(void) {
    return 0;
}
