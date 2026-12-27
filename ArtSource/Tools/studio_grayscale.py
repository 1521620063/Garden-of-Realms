"""Generate a luminance companion to each full-width studio image."""
from PIL import Image,ImageOps
from pathlib import Path
import sys

root = Path(sys.argv[1])
out = Path(__file__).resolve().parents[2]/'Docs'/'Verification'
prefix = 'M06-UE-' if '--ue' in sys.argv else 'M06-'
for width in (45,100,180):
    stem = f'{prefix}{width}'
    image = Image.open(root/(stem+'.png')).convert('RGB')
    image.save(out/(stem+'.png'))
    ImageOps.grayscale(image).save(out/(stem+'-gray.png'))
