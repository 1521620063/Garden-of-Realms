"""Build the offline M07 review page from the five UE capture rounds."""
import base64
import csv
from io import BytesIO
import json
from pathlib import Path
import sys

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
CIVS = ('FED', 'ARC', 'TAI', 'EMR', 'NGT')
ROLES = ('U01', 'U02', 'U06', 'U08', 'B01')


def capture_succeeded(report):
    if 'Result={Success} Name={RecognitionViewport}' not in report:
        return False
    if 'TEST COMPLETE. EXIT CODE:' in report:
        return 'TEST COMPLETE. EXIT CODE: 0' in report
    # Standalone -TestExit can close the process before the usual completion banner.
    return ('LogExit: Display: **** TestExit: Automation Test Queue Empty ****' in report
            and 'LogWindows: FPlatformMisc::RequestExitWithStatus(1, 0, FEngineLoop::Tick.GScopedTestExit)' in report)


def sample_surface(tile):
    # Keep probes outside the central silhouette and its immediate shadow.
    return tuple(tile.crop((x, y, x+10, y+12)).resize((1, 1), Image.Resampling.BOX).getpixel((0, 0))
                 for x in (4, 162) for y in (21, 60, 84, 119))


def different_surfaces(first, second):
    # One patch on each side may coincide on a textured floor. A prominent
    # feature on just one side is insufficient evidence of another surface.
    changes = [max(abs(x-y) for x, y in zip(a, b)) >= 10 for a, b in zip(first, second)]
    return sum(changes[:4]) >= 3 and sum(changes[4:]) >= 3


def build(prefix, log):
    report = log.read_text(encoding='utf-8', errors='replace')
    if not capture_succeeded(report):
        raise ValueError('RecognitionViewport must complete successfully')
    with (ROOT / 'ArtSource/AssetRegister.csv').open(encoding='utf-8-sig') as f:
        register = {r['OwnerId']: r for r in csv.DictReader(f) if r['Key'].endswith('_Mesh')}
    cards = []
    images = set()
    subjects = [f'{c}_{r}' for c in CIVS for r in ROLES] + ['EMR_B03']
    for slot, key in enumerate(subjects):
        row = register[key]
        if row['Batch'] != ('Remaining110' if key == 'EMR_B03' else 'First25') or row['Status'] != 'Accepted':
            raise ValueError(f'Unaccepted model {key}')
        faction, role = divmod(slot, 5)
        civ, kind = key.split('_')
        variants = []
        backgrounds = []
        for variant in range(5):
            seat = (faction + role + variant) % 5
            ground = (faction + 2*role + 3*variant) % 5
            name = f'{key}-v{variant}-s{seat}-g{ground}'
            if report.count('Recognition '+name) != 1:
                raise ValueError(f'Missing or repeated capture log for {name}')
            path = prefix.with_name(prefix.name + name + '.png')
            with Image.open(path) as shot:
                if shot.size != (1280, 722):
                    raise ValueError(f'Unexpected viewport size {path.name} {shot.size}')
                # A fixed native-pixel window. Never fit models to the card.
                tile = shot.convert('RGB').crop((552, 271, 728, 407))
                if max(high-low for low, high in tile.getextrema()) < 32:
                    raise ValueError(f'Empty view {path.name}')
                surface = sample_surface(tile)
                if any(not different_surfaces(surface, prev) for prev in backgrounds):
                    raise ValueError(f'Indistinguishable surfaces for {name}')
                backgrounds.append(surface)
                data = BytesIO()
                tile.save(data, 'PNG', optimize=True)
                payload = base64.b64encode(data.getvalue()).decode('ascii')
            if payload in images:
                raise ValueError(f'Duplicate capture {name}')
            images.add(payload)
            variants.append(dict(seat=seat, ground=ground, src='data:image/png;base64,'+payload))
        cards.append(dict(id=key, civ=civ, role=kind, name=row['NameZh'], variants=variants))
    template = Path(__file__).with_name('recognition.html')
    output = ROOT / 'Docs/Verification/M07-Recognition.html'
    content = json.dumps(cards, ensure_ascii=False, separators=(',', ':')).replace('<', chr(92)+'u003c')
    output.write_text(template.read_text(encoding='utf-8').replace('/*CARDS*/[]', content), encoding='utf-8')
    print(f'{output.name}: {len(cards)} subjects, {len(images)} unique views')


if __name__ == '__main__':
    build(*map(Path, sys.argv[1:]))
