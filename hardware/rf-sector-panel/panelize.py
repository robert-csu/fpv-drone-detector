#!/usr/bin/env python
"""Build the rf-sector panel (tray) from the single-board layout.

Run with KiCad's own Python so `pcbnew` matches the board file version, with KiCad closed:

  "/mnt/c/Program Files/KiCad/10.0/bin/python.exe" panelize.py <src.kicad_pcb> <out.kicad_pcb> ROWS COLS

Example (2x2, from the repo root, paths passed through wslpath -w on WSL):
  python.exe hardware/rf-sector-panel/panelize.py hardware/rf-sector/rf-sector.kicad_pcb \
      hardware/rf-sector-panel/rf-sector-panel.kicad_pcb 2 2

What it does: copies every footprint, track, via, zone and drawing of the source board ROWS x COLS times with a
GAP between boards, draws one panel outline (RAIL-wide frame, mouse-bite gaps, TAB-wide tabs on each board's top
and bottom edges only, keeping the J1 edge free), adds Ø0.5 mm NPTH mouse-bite holes on the board edge lines,
three 1 mm fiducials (3 mm mask opening, both sides) on the rails, a label, sets the aux origin to the panel corner,
refills zones and saves. The single-board outline is kept on Cmts.User for reference.
"""
import sys, uuid, pcbnew
from pcbnew import VECTOR2I
mm = pcbnew.FromMM

SRC, OUT = sys.argv[1], sys.argv[2]
ROWS, COLS = int(sys.argv[3]), int(sys.argv[4])
BX0, BY0, BW, BH = 120.0, 70.0, 50.0, 50.0            # source board outline (absolute KiCad coordinates)
GAP, RAIL, TAB = 2.0, 6.0, 5.0                        # mouse-bite gap, rail width, tab width (mm)
BITE_D, BITE_PITCH, BITE_N, BITE_OUT = 0.5, 0.8, 5, 0.1   # hole dia, pitch, holes per tab edge, offset into the gap
LABEL = f"rf-sector v1  {ROWS}x{COLS} panel  2026-10  break tabs, file nubs flush"

def dup(item):
    try: return item.Duplicate(False)
    except TypeError: return item.Duplicate()

b = pcbnew.LoadBoard(SRC)
fps, tracks, zones, drawings = list(b.GetFootprints()), list(b.GetTracks()), list(b.Zones()), list(b.GetDrawings())
edge = [d for d in drawings if d.GetLayer() == pcbnew.Edge_Cuts]
assert len(edge) == 1, f"expected one Edge.Cuts item on the source board, found {len(edge)}"
for r in range(ROWS):
    for c in range(COLS):
        if r == 0 and c == 0: continue
        off = VECTOR2I(mm(c * (BW + GAP)), mm(r * (BH + GAP)))
        for item in fps + tracks + zones + [d for d in drawings if d.GetLayer() != pcbnew.Edge_Cuts]:
            d = dup(item); d.Move(off); b.Add(d)
edge[0].SetLayer(pcbnew.Cmts_User)

PX0, PY0 = BX0 - GAP - RAIL, BY0 - GAP - RAIL
PW = COLS * BW + (COLS - 1) * GAP + 2 * GAP + 2 * RAIL
PH = ROWS * BH + (ROWS - 1) * GAP + 2 * GAP + 2 * RAIL
IX0, IX1, IY0, IY1 = PX0 + RAIL, PX0 + PW - RAIL, PY0 + RAIL, PY0 + PH - RAIL
def rect(x0, y0, x1, y1):
    p = pcbnew.SHAPE_POLY_SET(); p.NewOutline()
    for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1)): p.Append(mm(x), mm(y))
    return p
solid = rect(PX0, PY0, PX0 + PW, PY0 + PH)
cut = pcbnew.SHAPE_POLY_SET()
for k in range(ROWS + 1):
    y0 = IY0 + k * (BH + GAP); cut.BooleanAdd(rect(IX0, y0, IX1, y0 + GAP))
for k in range(COLS + 1):
    x0 = IX0 + k * (BW + GAP); cut.BooleanAdd(rect(x0, IY0, x0 + GAP, IY1))
tabs = pcbnew.SHAPE_POLY_SET(); bites = []
for r in range(ROWS):
    for c in range(COLS):
        bx, by = BX0 + c * (BW + GAP), BY0 + r * (BH + GAP)
        for xc in (bx + BW / 4, bx + 3 * BW / 4):
            for k in (r, r + 1):
                y0 = IY0 + k * (BH + GAP); tabs.BooleanAdd(rect(xc - TAB / 2, y0, xc + TAB / 2, y0 + GAP))
            for yedge, sgn in ((by, -1), (by + BH, +1)):
                for i in range(BITE_N):
                    bites.append((round(xc + (i - (BITE_N - 1) / 2) * BITE_PITCH, 4), round(yedge + sgn * BITE_OUT, 4)))
cut.BooleanSubtract(tabs)
solid.BooleanSubtract(cut)
try: solid.Simplify()
except TypeError: pass
def emit(chain):
    n = chain.PointCount()
    for i in range(n):
        s = pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(chain.CPoint(i)); s.SetEnd(chain.CPoint((i + 1) % n))
        s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(mm(0.05)); b.Add(s)
for i in range(solid.OutlineCount()):
    emit(solid.Outline(i))
    for j in range(solid.HoleCount(i)): emit(solid.Hole(i, j))
ds = b.GetDesignSettings(); ds.SetAuxOrigin(VECTOR2I(mm(PX0), mm(PY0))); ds.SetGridOrigin(VECTOR2I(mm(PX0), mm(PY0)))
pcbnew.ZONE_FILLER(b).Fill(b.Zones())
pcbnew.SaveBoard(OUT, b)

# ---- mouse bites, fiducials and labels are appended as text (avoids the SWIG LSET/pad-layer instability)
raw = open(OUT, 'rb').read().decode(); NL = "\r\n" if "\r\n" in raw else "\n"
u = lambda: str(uuid.uuid4())
def prop(name, val, layer):
    return (f'\t\t(property "{name}" "{val}"{NL}\t\t\t(at 0 0 0){NL}\t\t\t(layer "{layer}"){NL}\t\t\t(hide yes){NL}\t\t\t(uuid "{u()}"){NL}'
            f'\t\t\t(effects{NL}\t\t\t\t(font{NL}\t\t\t\t\t(size 1 1){NL}\t\t\t\t\t(thickness 0.15){NL}\t\t\t\t){NL}\t\t\t){NL}\t\t){NL}')
def bite_fp(x, y):
    return (f'\t(footprint "panel:MouseBite_NPTH_0.5mm"{NL}\t\t(layer "F.Cu"){NL}\t\t(uuid "{u()}"){NL}\t\t(at {x} {y}){NL}'
            f'\t\t(attr board_only exclude_from_pos_files exclude_from_bom){NL}' + prop("Reference", "BITE**", "F.SilkS") + prop("Value", "MouseBite", "F.Fab") +
            f'\t\t(pad "" np_thru_hole circle{NL}\t\t\t(at 0 0){NL}\t\t\t(size {BITE_D} {BITE_D}){NL}\t\t\t(drill {BITE_D}){NL}\t\t\t(layers "F&B.Cu" "*.Mask"){NL}\t\t\t(uuid "{u()}"){NL}\t\t){NL}\t){NL}')
def fid_fp(x, y):
    pads = "".join(f'\t\t(pad "" smd circle{NL}\t\t\t(at 0 0){NL}\t\t\t(size 1 1){NL}\t\t\t(layers "{s}.Cu" "{s}.Mask"){NL}\t\t\t(solder_mask_margin 1){NL}\t\t\t(uuid "{u()}"){NL}\t\t){NL}' for s in ("F", "B"))
    return (f'\t(footprint "panel:Fiducial_1mm_Mask3mm_BothSides"{NL}\t\t(layer "F.Cu"){NL}\t\t(uuid "{u()}"){NL}\t\t(at {x} {y}){NL}'
            f'\t\t(attr smd board_only exclude_from_pos_files exclude_from_bom){NL}' + prop("Reference", "FID**", "F.SilkS") + prop("Value", "Fiducial", "F.Fab") + pads + f'\t){NL}')
def text(s, x, y, layer, mirror):
    j = f'{NL}\t\t\t(justify mirror)' if mirror else ""
    return (f'\t(gr_text "{s}"{NL}\t\t(at {x} {y} 0){NL}\t\t(layer "{layer}"){NL}\t\t(uuid "{u()}"){NL}\t\t(effects{NL}\t\t\t(font{NL}\t\t\t\t(size 1.5 1.5){NL}\t\t\t\t(thickness 0.2){NL}\t\t\t){j}{NL}\t\t){NL}\t){NL}')
fid = [(PX0 + 10, PY0 + RAIL / 2), (PX0 + PW - 10, PY0 + RAIL / 2), (PX0 + 10, PY0 + PH - RAIL / 2)]
ins = "".join(bite_fp(x, y) for x, y in bites) + "".join(fid_fp(x, y) for x, y in fid)
ins += text(LABEL, PX0 + PW / 2, PY0 + RAIL / 2, "F.SilkS", False) + text(LABEL, PX0 + PW / 2, PY0 + PH - RAIL / 2, "B.SilkS", True)
k = raw.rstrip().rfind(")")
open(OUT, 'wb').write((raw[:k] + ins + raw[k:]).encode())
print(f"panel {ROWS}x{COLS}: {PW}x{PH} mm, {len(bites)} mouse-bite holes, {len(fid)} fiducials -> {OUT}")
