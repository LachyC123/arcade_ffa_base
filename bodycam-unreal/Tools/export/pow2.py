"""Sizes the painted pictures so Unreal can shrink them with distance, and makes the two blank ones. Run after pictures.mjs and level.py: python pow2.py"""
import os
from PIL import Image
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../Import/level/')
Image.new('RGB', (8, 8), (255, 255, 255)).save(R + 'T_One.png'); Image.new('RGB', (8, 8), (128, 128, 255)).save(R + 'T_Flat.png')
for f, s in (('T_Paper', (512, 1024)), ('T_FloorMask', (512, 1024)), ('T_FloorPaint', (1024, 2048))): Image.open(R + f + '.png').convert('RGB').resize(s, Image.LANCZOS).save(R + f + '.png', optimize=True)
