"""Sanctum 2's window in points (1200 x 853). The Blender scene (window.py) and Source/Layout.h use the same numbers: change both."""
W, H = 1200, 853
PLATE_W, PLATE_H = 366, 192
LX, RX = 27, 807
ROWS = (88, 291, 494)
MID = (403, 88, 394, 598)          # x y w h
FOOT = (27, 702, 1146, 112)
RING_R, RING_W, KNOB_R = 58.0, 9.0, 42.0
DIAL_DX, DIAL_DY = 92, 86          # from a left plate's corner; mirrored on the right
def plates():
    out = []
    for i in range(6):
        left = i < 3
        out.append((LX if left else RX, ROWS[i % 3], left))
    return out
def dial(i):
    x, y, left = plates()[i]
    return (x + DIAL_DX if left else x + PLATE_W - DIAL_DX, y + DIAL_DY)
def slot(i):                       # the little slider: x0, x1, y
    x, y, left = plates()[i]
    x0 = x + 180 if left else x + 24
    return x0, x0 + 162, y + 164
def thumb(i):                      # the small picture of the card: x y w h
    x, y, left = plates()[i]
    return ((x + 306 if left else x + 152), y + 18, 32, 73)
CARD = (491, 136, 219, 500)
KEYS = {                           # name: x y w h
    "bypass": (560, 24, 92, 34), "gear": (662, 24, 40, 34), "help": (710, 24, 40, 34),
    "prev": (764, 24, 40, 34), "preset": (812, 24, 312, 34), "next": (1132, 24, 40, 34),
    "cardl": (434, 365, 42, 44), "cardr": (725, 365, 42, 44),
    "listen": (287, 738, 108, 40),
    "w0": (411, 740, 86, 36), "w1": (503, 740, 86, 36), "w2": (595, 740, 86, 36), "w3": (687, 740, 86, 36), "w4": (779, 740, 86, 36), "w5": (871, 740, 86, 36),
    "same": (983, 716, 172, 38), "changes": (983, 762, 82, 36), "limit": (1073, 762, 82, 36),
}
SCREEN = (45, 722, 222, 72)
LOGO = (59, 42, 25)
