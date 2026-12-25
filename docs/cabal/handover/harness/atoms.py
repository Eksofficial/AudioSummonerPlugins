# Without a window manager some atoms JUCE expects do not exist and it stops with BadAtom: create them first, and stay connected.
import ctypes, time, sys
x = ctypes.CDLL('libX11.so.6'); x.XOpenDisplay.restype = ctypes.c_void_p; x.XInternAtom.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]; x.XFlush.argtypes = [ctypes.c_void_p]
d = x.XOpenDisplay(None)
for a in ('_MOTIF_WM_HINTS', '_NET_WM_WINDOW_TYPE', '_NET_WM_WINDOW_TYPE_NORMAL', '_NET_WM_STATE', '_NET_WM_STATE_SKIP_TASKBAR', '_NET_WM_STATE_ABOVE', '_KDE_NET_WM_WINDOW_TYPE_OVERRIDE', '_NET_WM_PING', 'WM_PROTOCOLS', 'WM_DELETE_WINDOW', 'WM_TAKE_FOCUS', '_NET_ACTIVE_WINDOW', '_NET_WM_PID', 'XdndAware'):
    x.XInternAtom(d, a.encode(), 0)
x.XFlush(d); time.sleep(float(sys.argv[1]))
