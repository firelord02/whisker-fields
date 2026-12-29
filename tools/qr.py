"""Makes the QR codes for installing on the 3DS. Usage: qr.py <raw base URL> <output folder>"""
import sys
import qrcode
from PIL import Image, ImageDraw, ImageFont
base, folder = sys.argv[1].rstrip('/'), sys.argv[2]
for name, path, title, note in (('qr-fbi', 'dist/whisker-fields.cia', 'Install with FBI', 'FBI > Remote Install > Scan QR Code'),
                                ('qr-universal-updater', 'unistore/whisker-fields.unistore', 'Add to Universal-Updater', 'Settings > Select UniStore > + > scan')):
    q = qrcode.QRCode(error_correction=qrcode.constants.ERROR_CORRECT_M, box_size=16, border=4)
    q.add_data(f'{base}/{path}'); q.make()
    im = q.make_image().convert('RGB'); w = im.width
    page = Image.new('RGB', (w, w + 130), 'white'); page.paste(im, (0, 100)); d = ImageDraw.Draw(page)
    f = lambda s: ImageFont.truetype('gfx/Fredoka-SemiBold.ttf', s)
    d.text((w / 2, 45), title, font=f(42), fill='#5E3423', anchor='mm'); d.text((w / 2, 92), note, font=f(26), fill='#86604E', anchor='mm')
    page.save(f'{folder}/{name}.png'); print(name, q.version, w)
