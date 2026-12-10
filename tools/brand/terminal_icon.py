# Draws moss's icon masters: a prompt, ">_", in moss on Moss's green-black block. The moss is tools\icon\moss-texture.png
# (cut from a photo of moss: Wikimedia Commons, "Moss high resolution.jpg", public domain; toned deep green to lime),
# mirrored into a tile, brightened a little so the prompt reads at 16 px. Drawn at 2048 and scaled down.
#   python tools/brand/terminal_icon.py      writes tools\icon\moss-icon-1024.png and moss-icon-256.png
import os
from PIL import Image, ImageDraw, ImageEnhance

ICON = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'icon')
INK = (0x14, 0x1A, 0x16, 255)   # Moss's green-black
K = 2                           # a 1024 design grid on a 2048 canvas

def S(v): return int(round(v * K))

# --- the moss: the patch, brightened, mirrored four ways into a seamless tile, tiled over the canvas ---
patch = ImageEnhance.Brightness(Image.open(os.path.join(ICON, 'moss-texture.png')).convert('RGBA')).enhance(1.35)
tile = Image.new('RGBA', (patch.width * 2, patch.height * 2))
tile.paste(patch, (0, 0))
tile.paste(patch.transpose(Image.FLIP_LEFT_RIGHT), (patch.width, 0))
tile.paste(patch.transpose(Image.FLIP_TOP_BOTTOM), (0, patch.height))
tile.paste(patch.transpose(Image.ROTATE_180), (patch.width, patch.height))
tile = tile.resize((int(tile.width * 1.6), int(tile.height * 1.6)), Image.LANCZOS)
moss = Image.new('RGBA', (S(1024), S(1024)))
for y in range(0, moss.height, tile.height):
    for x in range(0, moss.width, tile.width):
        moss.paste(tile, (x, y))

# --- the block, then ">" and "_" cut out of the moss ---
im = Image.new('RGBA', (S(1024), S(1024)), (0, 0, 0, 0))
ImageDraw.Draw(im).rounded_rectangle((0, 0, S(1024) - 1, S(1024) - 1), radius=S(230), fill=INK)
mask = Image.new('L', im.size, 0)
d = ImageDraw.Draw(mask)
x, y, h, w, t = 190, 300, 430, 280, 125   # the chevron: its box and stroke
d.polygon([(S(x), S(y)), (S(x + t), S(y)), (S(x + w), S(y + h / 2)), (S(x + t), S(y + h)), (S(x), S(y + h)), (S(x + w - t), S(y + h / 2))], fill=255)
d.rounded_rectangle((S(520), S(640), S(840), S(735)), radius=S(19), fill=255)
im.paste(moss, (0, 0), mask)

im.resize((1024, 1024), Image.LANCZOS).save(os.path.join(ICON, 'moss-icon-1024.png'))
im.resize((256, 256), Image.LANCZOS).save(os.path.join(ICON, 'moss-icon-256.png'))
print('wrote', os.path.normpath(ICON))
