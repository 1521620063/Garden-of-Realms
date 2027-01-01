"""Offline checks for the anonymous M07 review material."""
from pathlib import Path
import json
import re
import subprocess
import unittest
import runpy

HERE = Path(__file__).resolve().parent


class RecognitionReview(unittest.TestCase):
    def test_capture_exit(self):
        tools = HERE.parents[1] / 'ArtSource/Tools/build_recognition.py'
        check = runpy.run_path(str(tools))['capture_succeeded']
        success = 'Result={Success} Name={RecognitionViewport}\n'
        stop = 'LogExit: Display: **** TestExit: Automation Test Queue Empty ****\n'
        status = 'LogWindows: FPlatformMisc::RequestExitWithStatus(1, 0, FEngineLoop::Tick.GScopedTestExit)'
        self.assertTrue(check(success + 'TEST COMPLETE. EXIT CODE: 0'))
        self.assertTrue(check(success + stop + status))
        self.assertFalse(check(stop + status))
        self.assertFalse(check(success + status))
        self.assertFalse(check(success + stop + status.replace(', 0,', ', 1,')))
        self.assertFalse(check(success + 'TEST COMPLETE. EXIT CODE: 1\n' + stop + status))

    def test_surface_probes(self):
        from PIL import Image
        tools = runpy.run_path(str(HERE.parents[1] / 'ArtSource/Tools/build_recognition.py'))
        sample, distinct = tools['sample_surface'], tools['different_surfaces']

        grass = Image.new('RGB', (176, 136), (170, 191, 129))
        moss = Image.new('RGB', grass.size, (165, 187, 116))
        # A similar patch at the old probe must not hide a difference on both sides.
        moss.paste((169, 190, 120), (4, 84, 14, 96))
        self.assertTrue(distinct(sample(grass), sample(moss)))
        road = grass.copy()
        road.paste((205, 191, 165), (20, 10, 156, 130))
        self.assertFalse(distinct(sample(grass), sample(road)))
        road.paste((205, 191, 165), (0, 0, 20, 136))
        self.assertFalse(distinct(sample(grass), sample(road)))
        # Reject a duplicate surface with a single strongly contrasting feature.
        road = grass.copy()
        road.paste('white', (4, 84, 14, 96))
        self.assertFalse(distinct(sample(grass), sample(road)))
        self.assertFalse(distinct(sample(grass), sample(grass)))
        for change in (9, 10):
            shade = Image.new('RGB', grass.size, (170, 191, 129 - change))
            self.assertEqual(distinct(sample(grass), sample(shade)), change == 10)

    def test_review_is_complete(self):
        html = (HERE / 'M07-Recognition.html').read_text(encoding='utf-8')
        images = re.findall(r'data:image/png;base64,([A-Za-z0-9+/=]+)', html)
        self.assertEqual(len(images), 130)
        self.assertEqual(len(set(images)), 130)
        scripts = re.findall(r'<script>(.*?)</script>', html, re.S)
        self.assertEqual(len(scripts), 1)
        code = scripts[0].split('// Browser controls')[0]
        result = subprocess.run(['node', '-'], input=code + """
const assert = require('node:assert/strict');
const ids = Object.keys(civs).filter(k=>k!=='?').flatMap(c=>['U01','U02','U06','U08','B01'].map(r=>c+'_'+r));
ids.push('EMR_B03');
assert.deepEqual(shuffle(cards).map(c=>c.id).sort(),ids.sort());
for (const c of cards) {
  assert.equal(c.id,c.civ+'_'+c.role);
  for (const k of ['seat','ground']) assert.deepEqual(c.variants.map(v=>v[k]).sort(),[0,1,2,3,4]);
}
assert.throws(()=>score(cards,[]));
const answers = cards.map(c => ({role:c.role, civ:c.civ}));
const check = () => score(cards, answers);
const unit = cards.map((c,i)=>i).filter(i=>cards[i].role!=='B01' && cards[i].role!=='B03');
const outcomes = [check()];
for (const i of unit.slice(0,2)) {
  answers[i].role = 'B01';
  answers[i].civ = '?';
}
outcomes.push(check());
answers[unit[2]].role = '?';
outcomes.push(check());
answers[unit[2]].role = cards[unit[2]].role;
answers[unit[2]].civ = '?';
outcomes.push(check());
answers[unit[2]].civ = cards[unit[2]].civ;
const decoy = cards.findIndex(c=>c.role==='B03');
answers[decoy].role='B01';
outcomes.push(check());
answers[decoy].role='B03';
const core = cards.findIndex(c=>c.role==='B01');
answers[core].role='B03';
outcomes.push(check());
answers[core].role='B01';
answers[core].civ='?';
outcomes.push(check());
answers[core].civ = cards[core].civ;
answers[decoy].role='?';
outcomes.push(check());
answers[decoy].role='U01';
outcomes.push(check());
console.log(JSON.stringify(outcomes));
""", text=True, encoding='utf-8', capture_output=True, check=True)
        scores = json.loads(result.stdout)
        self.assertEqual([s['pass'] for s in scores], [True, True, False, False, False, False, False, False, False])
        self.assertEqual((scores[1]['roles'], scores[1]['civs'], scores[1]['cores']), (18, 18, 5))
        self.assertEqual((scores[4]['confusion'], scores[5]['confusion']), (1, 1))
        self.assertEqual(scores[6]['cores'], 4)


if __name__ == '__main__':
    unittest.main()
