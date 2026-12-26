"""A window as a PNG, without a screen shot program. PyGObject of Ubuntu 22.04 cannot hold a GskRenderNode, so this part goes through ctypes"""
import ctypes
def shot(win, path):
    g = ctypes.CDLL('libgtk-4.so.1'); P = ctypes.c_void_p
    for f, a, r in (('gtk_widget_paintable_new', [P], P), ('gtk_snapshot_new', [], P), ('gdk_paintable_snapshot', [P, P, ctypes.c_double, ctypes.c_double], None), ('gtk_snapshot_free_to_node', [P], P), ('gtk_native_get_renderer', [P], P), ('gsk_renderer_render_texture', [P, P, P], P), ('gdk_texture_save_to_png', [P, ctypes.c_char_p], ctypes.c_int)):
        getattr(g, f).argtypes, getattr(g, f).restype = a, r
    w = hash(win); p = g.gtk_widget_paintable_new(w); s = g.gtk_snapshot_new(); g.gdk_paintable_snapshot(p, s, win.get_width(), win.get_height()); n = g.gtk_snapshot_free_to_node(s)
    t = g.gsk_renderer_render_texture(g.gtk_native_get_renderer(w), n, None); return bool(g.gdk_texture_save_to_png(t, str(path).encode()))
