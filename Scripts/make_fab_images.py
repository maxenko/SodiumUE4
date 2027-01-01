#!/usr/bin/env python3
"""Makes the thumbnail and gallery images for the Fab listing from the Blueprint screenshots in Docs/Images."""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
SHOTS = ROOT / "Docs" / "Images"
OUTPUT = ROOT / "FabUpload" / "Images"
SIZE = (1920, 1080)
BACKGROUND = (38, 38, 38)  # The graph background of the editor, so that the screenshots have no visible border
ACCENT = (64, 196, 176)
WHITE = (240, 240, 240)
GRAY = (176, 176, 176)
MARGIN = 100

GALLERY = [
    ("encrypt-text", "Encrypt text and data", "One key, no nonces to manage"),
    ("save-game", "Encrypted save games", "Any modification is detected when loading"),
    ("password-login", "Password hashing", "Argon2id, running in the background"),
    ("password-data", "Encrypt with a password", "The salt is stored with the data"),
    ("public-key", "Public key encryption", "Only the recipient can read the message"),
    ("signature", "Signatures", "Verify that data is genuine"),
    ("client-server", "Keys for a client and a server", "Fresh session keys for every connection"),
    ("files", "File encryption", "Files of any size, without loading them into memory"),
]


def font(size, bold=False):
    for name in (("segoeuib.ttf", "arialbd.ttf") if bold else ("segoeui.ttf", "arial.ttf")):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default(size)


def canvas():
    image = Image.new("RGB", SIZE, BACKGROUND)
    draw = ImageDraw.Draw(image)
    draw.rectangle((0, 0, SIZE[0], 12), fill=ACCENT)
    return image, draw


def paste_fitted(image, shot, box):
    left, top, right, bottom = box
    scale = min((right - left) / shot.width, (bottom - top) / shot.height)
    shot = shot.resize((round(shot.width * scale), round(shot.height * scale)), Image.LANCZOS)
    image.paste(shot, (left + (right - left - shot.width) // 2, top + (bottom - top - shot.height) // 2))


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)

    image, draw = canvas()
    draw.text((MARGIN, 90), "Sodium Encryption", font=font(150, True), fill=WHITE)
    draw.text((MARGIN + 6, 285), "Encryption, signatures and passwords for Blueprint and C++", font=font(56), fill=ACCENT)
    # The upper half of this graph still reads well at thumbnail size.
    shot = Image.open(SHOTS / "encrypt-text.png").convert("RGB")
    paste_fitted(image, shot.crop((480, 0, shot.width, 190)), (MARGIN, 440, SIZE[0] - MARGIN, 980))
    image.save(OUTPUT / "00_thumbnail.png")

    for index, (name, title, subtitle) in enumerate(GALLERY, 1):
        image, draw = canvas()
        draw.text((MARGIN, 60), title, font=font(80, True), fill=WHITE)
        draw.text((MARGIN + 3, 165), subtitle, font=font(42), fill=GRAY)
        paste_fitted(image, Image.open(SHOTS / f"{name}.png").convert("RGB"), (60, 260, SIZE[0] - 60, SIZE[1] - 40))
        image.save(OUTPUT / f"{index:02}_{name.replace('-', '_')}.png")
    print(f"Wrote {len(GALLERY) + 1} images to {OUTPUT}")


if __name__ == "__main__":
    main()
