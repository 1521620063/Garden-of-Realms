"""Shared Federation infantry chassis with two original shoulder assemblies."""
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_realm
from export_parts import export_piece
from export_rifleman import rifleman


def soldier(code):
    model = rifleman()
    model.key = code + '_Mesh'
    del model.parts['Rifle']
    model.sockets.clear()
    return model


def lancer():
    m = soldier('FED_U04')
    m.part = 'Tube'
    m.sockets['Muzzle'] = (1.92, -.48, 1.70)
    def band(x, length, radius, material):
        m.rod((x, -.48, 1.70), (x + length, -.48, 1.70), radius, material, n=12)
    band(-.76, 2.63, .166, 'steel')
    band(-.84, .18, .215, 'graphite')
    band(-.63, .08, .185, 'orange')
    band(.18, .82, .193, 'ceramic')
    band(1.07, .09, .185, 'orange')
    band(1.64, .27, .216, 'steel')
    band(1.91, .01, .159, 'graphite')
    m.box((.31, -.33, 1.55), (.23, .36, .13), 'steel')
    m.rod((.24, -.21, 1.62), (.53, -.21, 1.62), .085, 'graphite')
    m.rod((.53, -.21, 1.62), (.56, -.21, 1.62), .07, 'glass')
    for x, y in ((.28, -.42), (.7, -.36)):
        m.rod((x, -.48, 1.61), (x, y, 1.20), .061, 'graphite')
        m.box((x, y, 1.24), (.17, .16, .095), 'steel')
    m.part = 'Bolt'
    m.box((-.16, -.66, 1.70), (.40, .09, .12), 'orange')
    m.rod((-.31, -.66, 1.70), (-.31, -.83, 1.70), .055, 'graphite')
    return m


def tracker():
    m = soldier('FED_U05')
    m.part = 'Rack'
    m.box((-.34, 0, 1.45), (.32, .76, .72), 'graphite', .065)
    m.rod((-.32, -.66, 1.67), (-.32, .66, 1.67), .13, 'steel')
    for side, suffix in ((1, 'L'), (-1, 'R')):
        y = side * .63
        m.part = 'Rail' + suffix
        m.box((-.32, y, 1.90), (.35, .38, 1.45), 'steel')
        m.box((-.32, y, 2.36), (.39, .42, .53), 'ceramic')
        m.box((-.32, y, 2.52), (.407, .435, .085), 'orange')
        m.box((-.32, y, 2.64), (.32, .33, .055), 'graphite')
        m.sockets['Rail_' + suffix] = (-.32, y, 2.68)
        m.part = 'Rocket' + suffix
        m.rod((-.32, y, 2.64), (-.32, y, 2.82), .124, 'white')
        m.rod((-.32, y, 2.82), (-.32, y, 3.03), .124, 'orange', .02)
    return m


if __name__ == '__main__':
    root = export_realm.OUT
    for folder, build, pivots in [
        ('Lancer', lancer, dict(Tube=(0, -.48, 1.70), Bolt=(-.16, -.66, 1.70))),
        ('Tracker', tracker, dict(Rack=(-.32, 0, 1.67), RailL=(-.32, .63, 1.67),
                                RailR=(-.32, -.63, 1.67), RocketL=(-.32, .63, 2.68), RocketR=(-.32, -.63, 2.68)))]:
        export_realm.OUT = root / folder
        export_realm.OUT.mkdir(exist_ok=True)
        entry = export_realm.export('Civilizations/Federation', build)
        export_realm.reset()
        model = build()
        for name, pivot in pivots.items():
            sockets = {k: v for k, v in model.sockets.items()
                       if name == 'Tube' or name == k.replace('_', '')}
            export_realm.reset()
            export_piece(model, name, [name], pivot, folder, model.key.removesuffix('Mesh'), sockets)
        entry.update(Pivots=pivots, SharedBody='FED_U03')
        (export_realm.OUT / (folder + '.json')).write_text(json.dumps(entry, indent=2) + '\n', encoding='utf-8')
