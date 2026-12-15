"""Every wide, bold plate (PLATE_W=900 python3 export.py NAME): the cards are in specs_wide_a.py to specs_wide_d.py, laid out with
wide.py's bold() (docs/SANCTUM_RERENDER.md)."""
import importlib
WIDE = []
for _m in ("specs_wide_a", "specs_wide_b", "specs_wide_c", "specs_wide_d"):
    try: WIDE += importlib.import_module(_m).CARDS
    except ModuleNotFoundError: pass
