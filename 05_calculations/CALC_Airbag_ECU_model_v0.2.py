"""Topic 5 calculation model v0.2: FMEDA, SFF, DC, PFD, PFH, CCF, SIL check.

Airbag ECU, HS Harz Functional Safety portfolio WiSe 2026.
Formulas: IEC 61508-6 Annex B (simplified equations), IEC 61508-2 Tables 2/3.
All failure rates in FIT (1 FIT = 1e-9 /h).
"""
import copy, json, sys

FIT = 1e-9

# ---------------------------------------------------------------- parameters
BASE = dict(
    T1=15 * 8760,     # h, mission time = no proof test of DU faults (15 years, ECU counted as always on)
    MTTR=168.0,       # h, lamp on -> repair within 1 week (includes detection at next power-on)
    MRT=168.0,        # h
    beta=0.05,        # CCF factor undetected (IEC 61508-6 Annex D, estimate)
    betaD=0.025,      # CCF factor detected
    rate_factor=1.0,  # sensitivity: multiply all failure rates
    dc_shift=0,       # sensitivity: 0 = as claimed, 1 = one Annex A level lower
    A08=True,         # main ECU needs both crash frames (SD A-08, confirmed by role 7)
    pot=True,         # power-on test of watchdog, supply monitor and reference (SR-11, SRS v0.5)
)

# ---------------------------------------------------------------- failure rates (input from HWD 7.13, updated)
# id, part, qty, FIT per part, source
FR = [
    ("FR-01", "SAM3X8E controller (Arduino Due)", 2, 540, "Course value, Exercise 06 (HWD 7.13)"),
    ("FR-02", "Due periphery (regulator, crystal)", 2, 50, "Estimate (HWD 7.13)"),
    ("FR-03", "Acceleration sensors ADXL1005 / ADXL1002", 2, 20, "Estimate (HWD 7.13)"),
    ("FR-04", "Gyroscope ADXRS652, pressure sensor MPXHZ6115A", 2, 25, "Estimate (HWD 7.13)"),
    ("FR-05", "Window watchdog TPS3430", 2, 25, "SN 29500-2 reference, mixed-signal IC, 55 °C (was 20)"),
    ("FR-06", "Supply monitor TPS3809K33", 2, 25, "SN 29500-2 reference, mixed-signal IC, 55 °C (was 10)"),
    ("FR-07", "Voltage reference LM4040", 2, 5, "Estimate (HWD 7.13)"),
    ("FR-08", "CAN transceiver SN65HVD230", 2, 25, "SN 29500-2 reference, mixed-signal IC, 55 °C (was 20)"),
    ("FR-09", "Transistors BC337 / BC327", 9, 5, "Estimate (HWD 7.13)"),
    ("FR-10", "Resistors", 60, 0.5, "Estimate (HWD 7.13)"),
    ("FR-11", "Ceramic capacitors", 12, 0.5, "Estimate (HWD 7.13)"),
    ("FR-12", "Electrolytic capacitor 4700 uF", 1, 5, "Estimate (HWD 7.13)"),
    ("FR-13", "Diode 1N5819", 1, 2, "Estimate (HWD 7.13)"),
    ("FR-14", "LEDs (airbag outputs, lamp)", 4, 5, "Estimate (HWD 7.13)"),
    ("FR-15", "Baby-seat switch", 1, 10, "Estimate (HWD 7.13)"),
]

# DC levels of IEC 61508-2 Annex A
LEVELS = [0.0, 0.60, 0.90, 0.99]
def shift(dc, n):
    if n == 0 or dc == 0:
        return dc
    i = LEVELS.index(dc)
    return LEVELS[max(0, i - n)]

# ---------------------------------------------------------------- FMEDA rows per safety goal
# row: (group, item, FR id, lambda FIT, S, D, NE, DC, mechanism, type)
# group: 'A', 'B' (channels) or 'C' (common, in series)
# S + D + NE = 1. NE = no effect / latent loss of a diagnostic (not used in SFF).
def rows_sg01():
    r = []
    for ch, acc, mcu_lbl in (("A", "Acceleration sensor 1 (ADXL1005)", "Due 1"), ("B", "Acceleration sensor 2 (ADXL1002)", "Due 2")):
        r += [
            (ch, f"Controller SAM3X8E ({mcu_lbl})", "FR-01", 540, .5, .5, 0, .90, "DM-03/04 readback by both channels, DM-06 window watchdog, DM-08 redundant data", "B"),
            (ch, "Regulator, crystal", "FR-02", 50, .5, .5, 0, .90, "DM-06 own time base, HR-07 supply monitor", "B"),
            (ch, acc, "FR-03", 20, .5, .5, 0, .99, "DM-01 range check, DM-02 comparison of two diverse sensors", "B"),
            (ch, "Watchdog TPS3430", "FR-05", 25, .5, 0, .5, 0, "Spurious reset = safe. No reset = latent", "B"),
            (ch, "Supply monitor TPS3809K33", "FR-06", 25, .5, 0, .5, 0, "False reset = safe. No reset = latent", "B"),
            (ch, "Reference LM4040", "FR-07", 5, .5, 0, .5, 0, "False alarm = safe. Drift = latent", "A"),
            (ch, "Resistors (dividers, pull-downs)", "FR-10", 12.5, .7, .3, 0, .90, "DM-01, DM-04", "A"),
            (ch, "Ceramic capacitors", "FR-11", 3 if ch == "A" else 2, .7, .3, 0, .90, "DM-01", "A"),
        ]
    r += [
        ("A", "Low-side switches LS1, LS2 (2 x BC337)", "FR-09", 10, .5, .5, 0, .99, "Short: DM-04 readback every cycle, both channels", "A"),
        ("B", "High-side switches HS1, HS2 (2 x BC327 + BC337)", "FR-09", 20, .5, .5, 0, .99, "Short: DM-04 readback every cycle, both channels", "A"),
    ]
    return r

def rows_sg03():
    r = []
    for ch, acc, mcu_lbl in (("A", "Acceleration sensor 1 (ADXL1005)", "Due 1"), ("B", "Acceleration sensor 2 (ADXL1002)", "Due 2")):
        r += [
            (ch, f"Controller SAM3X8E ({mcu_lbl})", "FR-01", 540, .5, .5, 0, .90, "DM-05 self-test, DM-06 window watchdog, DM-08 redundant data", "B"),
            (ch, "Regulator, crystal", "FR-02", 50, .5, .5, 0, .90, "DM-06 own time base, HR-07 supply monitor", "B"),
            (ch, acc, "FR-03", 20, .5, .5, 0, .90, "DM-01 range check, DM-02 comparison while driving", "B"),
            (ch, "Watchdog TPS3430", "FR-05", 25, .5, 0, .5, 0, "Spurious reset = lamp on. No reset = latent", "B"),
            (ch, "Supply monitor TPS3809K33", "FR-06", 25, .5, 0, .5, 0, "False reset = lamp on. No reset = latent", "B"),
            (ch, "Reference LM4040", "FR-07", 5, .5, 0, .5, 0, "False alarm = lamp on. Drift = latent", "A"),
            (ch, "Resistors", "FR-10", 12.5, .7, .3, 0, .90, "DM-01, DM-04", "A"),
            (ch, "Ceramic capacitors", "FR-11", 3 if ch == "A" else 2, .7, .3, 0, .90, "DM-01", "A"),
        ]
    r += [
        ("A", "Gyroscope, pressure sensor (plausibility, SWI6 7.6)", "FR-04", 50, .5, .5, 0, .90, "DM-01 range check, DM-02 plausibility fault flag", "B"),
        ("A", "Low-side switches LS1, LS2 (2 x BC337)", "FR-09", 10, .5, .5, 0, .99, "Open: DM-05 output test at power-on with readback", "A"),
        ("B", "High-side switches HS1, HS2 (2 x BC327 + BC337)", "FR-09", 20, .5, .5, 0, .99, "Open: DM-05 output test at power-on with readback", "A"),
        ("C", "Airbag outputs (2 LEDs = squibs)", "FR-14", 10, 0, 1, 0, .99, "Open or short: DM-05 output test (RB LS level)", "A"),
        ("C", "Series resistors 150 Ohm", "FR-10", 1, .5, .5, 0, .99, "Open: DM-05 output test", "A"),
        ("C", "Diode 1N5819 (firing supply)", "FR-13", 2, .5, .5, 0, .99, "Open: firing supply read by ADC (HR-07)", "A"),
    ]
    return r

def rows_sg02():
    r = []
    for ch, mcu_lbl in (("A", "Due 1"), ("B", "Due 2")):
        r += [
            (ch, f"Controller SAM3X8E ({mcu_lbl})", "FR-01", 540, .5, .5, 0, .90, "DM-10 input check, DM-06, DM-08", "B"),
            (ch, "Regulator, crystal", "FR-02", 50, .5, .5, 0, .90, "DM-06, HR-07", "B"),
        ]
    r += [
        ("A", "Passenger low-side switch LS2 (BC337)", "FR-09", 5, .5, .5, 0, .99, "Short: DM-04 readback", "A"),
        ("B", "Passenger high-side switch HS2 (BC327 + BC337)", "FR-09", 10, .5, .5, 0, .99, "Short: DM-04 readback", "A"),
        ("C", "Baby-seat switch: stuck at 'no baby seat'", "FR-15", 5, 0, 1, 0, 0, "None. Same level as an empty seat (HARA v0.5 7.3)", "A"),
        ("C", "Baby-seat switch: stuck at 'baby seat'", "FR-15", 5, 1, 0, 0, 0, "Passenger airbag suppressed = safe for SG-02", "A"),
        ("C", "Resistor 3.3 kOhm (open)", "FR-10", .25, 0, 1, 0, 0, "None. Same level as 'no baby seat'", "A"),
        ("C", "Resistor 3.3 kOhm (short), 10 kOhm, pull-up", "FR-10", 1.25, 1, 0, 0, 0, "Invalid level -> SS-02 (DM-10)", "A"),
    ]
    return r

def rows_sg04():
    r = []
    for ch, mcu_lbl in (("A", "Due 1"), ("B", "Due 2")):
        r += [
            (ch, f"Controller SAM3X8E ({mcu_lbl})", "FR-01", 540, .5, .5, 0, .90, "DM-06, DM-07 status frame every 10 ms", "B"),
            (ch, "Regulator, crystal", "FR-02", 50, .5, .5, 0, .90, "DM-06, HR-07", "B"),
            (ch, "CAN transceiver SN65HVD230", "FR-08", 25, .25, .75, 0, .90, "DM-07 alive counter, CRC, timeout at main ECU", "B"),
        ]
    return r

def rows_sg05():
    r = []
    for ch, acc, mcu_lbl in (("A", "Acceleration sensor 1 (ADXL1005)", "Due 1"), ("B", "Acceleration sensor 2 (ADXL1002)", "Due 2")):
        r += [
            (ch, f"Controller SAM3X8E ({mcu_lbl})", "FR-01", 540, .5, .5, 0, .90, "DM-11 crash frame gating, DM-06, DM-08", "B"),
            (ch, "Regulator, crystal", "FR-02", 50, .5, .5, 0, .90, "DM-06, HR-07", "B"),
            (ch, acc, "FR-03", 20, .5, .5, 0, .99, "DM-01, DM-02", "B"),
            (ch, "CAN transceiver SN65HVD230", "FR-08", 25, 1, 0, 0, 0, "Cannot build a valid frame (CRC, counter)", "B"),
        ]
    return r

SG = {
    "SG-01": dict(goal="No firing without a valid crash event", sil=3, mode="PFH", target=1e-7, arch="1oo2",
                  rows=rows_sg01, pmhf=1e-8, spfm=.99, lfm=.90),
    "SG-02": dict(goal="Suppress passenger airbag with baby seat or invalid input", sil=2, mode="PFD", target=1e-2, arch="1oo2+C",
                  rows=rows_sg02, pmhf=1e-7, spfm=.90, lfm=.60),
    "SG-03": dict(goal="Fire driver and adult passenger airbag in a crash", sil=2, mode="PFD", target=1e-2, arch="series",
                  rows=rows_sg03, pmhf=1e-7, spfm=.90, lfm=.60),
    "SG-04": dict(goal="Send crash frame in time", sil=1, mode="PFD", target=1e-1, arch="series",
                  rows=rows_sg04, pmhf=None, spfm=None, lfm=None),
    "SG-05": dict(goal="No crash frame without a valid crash event", sil=2, mode="PFH", target=1e-6, arch="1oo2",
                  rows=rows_sg05, pmhf=1e-7, spfm=.90, lfm=.60),
}

# IEC 61508-2 Table 2 (type A) and Table 3 (type B): max SIL by SFF band and HFT
def max_sil(sff, hft, typ):
    band = 0 if sff < .60 else 1 if sff < .90 else 2 if sff < .99 else 3
    tabA = [[1, 2, 3], [2, 3, 4], [3, 4, 4], [3, 4, 4]]
    tabB = [[0, 1, 2], [1, 2, 3], [2, 3, 4], [3, 4, 4]]
    t = tabA if typ == "A" else tabB
    return t[band][min(hft, 2)]

def split(rows, p):
    out = []
    for (g, item, fr, lam, s, d, ne, dc, mech, typ) in rows:
        lam = lam * p["rate_factor"]
        dc2 = shift(dc, p["dc_shift"])
        out.append(dict(group=g, item=item, fr=fr, lam=lam, lS=lam * s, lDD=lam * d * dc2, lDU=lam * d * (1 - dc2),
                        lNE=lam * ne, dc=dc2, mech=mech, type=typ))
    return out

def agg(items):
    S = sum(i["lS"] for i in items); DD = sum(i["lDD"] for i in items); DU = sum(i["lDU"] for i in items)
    NE = sum(i["lNE"] for i in items)
    D = DD + DU
    return dict(lS=S, lDD=DD, lDU=DU, lNE=NE, lD=D, lam=S + D + NE,
                SFF=(S + DD) / (S + D) if S + D else 1.0, DC=DD / D if D else 1.0)

def pfd_1oo1(DD, DU, p):
    return DU * FIT * (p["T1"] / 2 + p["MRT"]) + DD * FIT * p["MTTR"]

def tce(DD, DU, p):
    D = DD + DU
    return (DU / D) * (p["T1"] / 2 + p["MRT"]) + (DD / D) * p["MTTR"]

def tge(DD, DU, p):
    D = DD + DU
    return (DU / D) * (p["T1"] / 3 + p["MRT"]) + (DD / D) * p["MTTR"]

def pfd_1oo2(DD, DU, p):
    b, bD = p["beta"], p["betaD"]
    lDD, lDU = DD * FIT, DU * FIT
    return (2 * ((1 - bD) * lDD + (1 - b) * lDU) ** 2 * tce(DD, DU, p) * tge(DD, DU, p)
            + bD * lDD * p["MTTR"] + b * lDU * (p["T1"] / 2 + p["MRT"]))

def pfh_1oo2(DD, DU, p):
    b, bD = p["beta"], p["betaD"]
    lDD, lDU = DD * FIT, DU * FIT
    indep = 2 * ((1 - bD) * lDD + (1 - b) * lDU) * (1 - b) * lDU * tce(DD, DU, p)
    return indep + b * lDU, indep, b * lDU

def evaluate(p=None):
    p = dict(BASE, **(p or {}))
    res = {}
    for sg, cfg in SG.items():
        items = split(cfg["rows"](), p)
        gA = agg([i for i in items if i["group"] == "A"])
        gB = agg([i for i in items if i["group"] == "B"])
        gC = agg([i for i in items if i["group"] == "C"])
        allg = agg(items)
        # worse channel used for both channels in the 1oo2 formula (conservative)
        worst = gA if gA["lD"] >= gB["lD"] else gB
        r = dict(A=gA, B=gB, C=gC, all=allg, items=items)
        arch = cfg["arch"]
        if sg == "SG-05" and not p["A08"]:
            arch = "either"
        r["arch"] = arch
        if cfg["mode"] == "PFH":
            if arch == "1oo2":
                val, indep, ccf = pfh_1oo2(worst["lDD"], worst["lDU"], p)
                r.update(value=val, indep=indep, ccf=ccf)
            else:  # either channel alone can violate the goal
                val = (gA["lDU"] + gB["lDU"]) * FIT
                r.update(value=val, indep=val, ccf=0.0)
        else:
            if arch == "series":
                val = sum(pfd_1oo1(i["lDD"], i["lDU"], p) for i in items)
                r.update(value=val, ccf=0.0)
            else:  # 1oo2 channels + common series part
                v12 = pfd_1oo2(worst["lDD"], worst["lDU"], p)
                vc = sum(pfd_1oo1(i["lDD"], i["lDU"], p) for i in items if i["group"] == "C")
                r.update(value=v12 + vc, v12=v12, vC=vc,
                         ccf=p["betaD"] * worst["lDD"] * FIT * p["MTTR"] + p["beta"] * worst["lDU"] * FIT * (p["T1"] / 2 + p["MRT"]))
        r["pass_value"] = r["value"] < cfg["target"]
        # ---- architectural constraints (Route 1H), per subsystem
        subs = []
        def sub(name, its, hft):
            a = agg(its)
            typ = "B" if any(i["type"] == "B" for i in its) else "A"
            ms = max_sil(a["SFF"], hft, typ)
            subs.append(dict(name=name, SFF=a["SFF"], HFT=hft, type=typ, max_sil=ms))
        def pick(keys):
            return [i for i in items if any(k in i["item"] for k in keys)]
        if sg in ("SG-01", "SG-05"):
            hft = 1 if arch == "1oo2" else 0
            sub("Sensors (acceleration 1, 2)", pick(["Acceleration"]), hft)
            sub("Logic (Due 1, Due 2 + periphery, monitors)", pick(["Controller", "Regulator", "Watchdog", "Supply monitor", "Reference", "Resistors", "Ceramic"]), hft)
            if sg == "SG-01":
                sub("Final elements (HS and LS in series)", pick(["switches"]), 1)
        elif sg == "SG-03":
            sub("Sensors (acceleration 1, 2, gyroscope, pressure; all needed)", pick(["Acceleration", "Gyroscope"]), 0)
            sub("Logic (Due 1, Due 2; both needed)", pick(["Controller", "Regulator", "Watchdog", "Supply monitor", "Reference", "Resistors", "Ceramic"]), 0)
            sub("Final elements (HS, LS, squib, diode)", pick(["switches", "Airbag outputs", "Series resistors", "Diode"]), 0)
        elif sg == "SG-02":
            sub("Sensor (baby-seat switch and resistors)", [i for i in items if i["group"] == "C"], 0)
            sub("Logic (Due 1, Due 2; either suppresses)", pick(["Controller", "Regulator"]), 1)
            sub("Final elements (HS2, LS2; either suppresses)", pick(["Passenger"]), 1)
        elif sg == "SG-04":
            sub("Logic + CAN (Due 1, Due 2; both frames needed)", items, 0)
        r["subsystems"] = subs
        r["route1h_sil"] = min(s["max_sil"] for s in subs)
        r["pass_arch"] = r["route1h_sil"] >= cfg["sil"]
        # ---- ISO 26262 metrics (approximation)
        if cfg["spfm"] is not None:
            lam_sr = allg["lS"] + allg["lD"] + allg["lNE"]
            if arch in ("1oo2",):
                spf_rf = 0.0  # one channel alone cannot violate the goal
                latent = gA["lDU"] + gB["lDU"] + (0 if p["pot"] else gA["lNE"] + gB["lNE"])
                pmhf = r["value"] if cfg["mode"] == "PFH" else r["value"] / p["T1"]
            elif arch == "1oo2+C":
                spf_rf = gC["lDU"]
                latent = gA["lDU"] + gB["lDU"] + (0 if p["pot"] else allg["lNE"])
                pmhf = (gC["lDU"] + 0.0) * FIT
            else:  # series / either
                spf_rf = allg["lDU"]
                latent = 0 if p["pot"] else allg["lNE"]
                pmhf = allg["lDU"] * FIT
            r["SPFM"] = 1 - spf_rf / lam_sr
            r["LFM"] = 1 - latent / (lam_sr - spf_rf)
            r["PMHF"] = pmhf
            r["pass_iso"] = (r["SPFM"] >= cfg["spfm"]) and (r["LFM"] >= cfg["lfm"]) and (pmhf < cfg["pmhf"])
        res[sg] = r
    return p, res

def fmt(x):
    return f"{x:.2e}"

if __name__ == "__main__":
    p, res = evaluate()
    for sg, r in res.items():
        c = SG[sg]
        print(f"\n== {sg} SIL{c['sil']} {c['mode']} target<{c['target']:.0e} arch={r['arch']}")
        for g in ("A", "B", "C"):
            a = r[g]
            if a["lam"]:
                print(f"  {g}: lam={a['lam']:.1f} S={a['lS']:.1f} DD={a['lDD']:.2f} DU={a['lDU']:.2f} NE={a['lNE']:.1f} SFF={a['SFF']*100:.1f}% DC={a['DC']*100:.1f}%")
        print(f"  value={fmt(r['value'])} pass={r['pass_value']}  ccf={fmt(r.get('ccf',0))}")
        for s in r["subsystems"]:
            print(f"   sub {s['name']}: SFF={s['SFF']*100:.1f}% HFT={s['HFT']} type {s['type']} -> SIL{s['max_sil']}")
        print(f"  Route1H SIL={r['route1h_sil']} pass={r['pass_arch']}")
        if "SPFM" in r:
            print(f"  SPFM={r['SPFM']*100:.1f}% LFM={r['LFM']*100:.1f}% PMHF={fmt(r['PMHF'])} pass_iso={r['pass_iso']}")
    print("\nTotal FIT (FR table):", sum(q * f for _, _, q, f, _ in FR))
    # sensitivity
    print("\nSensitivity:")
    cases = [("Baseline", {}), ("Failure rates x2", {"rate_factor": 2}), ("beta 2 % (course)", {"beta": .02, "betaD": .02}),
             ("beta 10 %", {"beta": .10, "betaD": .05}), ("DC one level lower", {"dc_shift": 1}), ("SG-05 without A-08", {"A08": False}),
             ("Without power-on test (LFM)", {"pot": False}), ("Mission time 10 years", {"T1": 10 * 8760}), ("Mission time 20 years", {"T1": 20 * 8760})]
    for name, ov in cases:
        _, rr = evaluate(ov)
        print(f"  {name:24s} " + "  ".join(f"{sg}:{fmt(rr[sg]['value'])}{'' if rr[sg]['pass_value'] else '!'}" for sg in rr))
