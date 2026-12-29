#!/usr/bin/env python3
"""Combine receipt photos (pages in order) into one clean, consistently named PDF."""
import argparse
import json
import re
import sys
from pathlib import Path

try:
    from PIL import Image, ImageOps
except ImportError:
    sys.exit("Pillow is required: pip install pillow")


def clean(text):
    """Remove characters that are unsafe in file names, keeping accents and '&'."""
    text = re.sub(r'[\\/:*?"<>|\x00-\x1f]', " ", text)
    return re.sub(r"\s+", " ", text).strip(" .")


def load_page(path, max_side, gray):
    if path.suffix.lower() in (".heic", ".heif"):
        try:
            import pillow_heif
        except ImportError:
            sys.exit("HEIC photos need: pip install pillow-heif")
        pillow_heif.register_heif_opener()
    try:
        with Image.open(path) as source:
            image = ImageOps.exif_transpose(source)
            if image.mode in ("RGBA", "LA", "P"):
                # Flatten transparency onto white; a plain convert turns it black.
                image = image.convert("RGBA")
                page = Image.new("RGB", image.size, "white")
                page.paste(image, mask=image.getchannel("A"))
            else:
                page = image.convert("RGB")
    except OSError as error:
        sys.exit(f"Cannot read {path}: {error}")
    page.thumbnail((max_side, max_side), Image.Resampling.LANCZOS)
    if gray:
        page = ImageOps.grayscale(page)
    return ImageOps.autocontrast(page, cutoff=0.5, preserve_tone=not gray)


def valid_date(value):
    if value != "undated":
        from datetime import date
        try:
            if date.fromisoformat(value).isoformat() != value:
                raise ValueError
        except ValueError:
            raise argparse.ArgumentTypeError("use YYYY-MM-DD or 'undated'")
    return value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("images", nargs="+", type=Path)
    parser.add_argument("--business", required=True)
    parser.add_argument("--date", default="undated", type=valid_date)
    parser.add_argument("--total", default="no-total")
    parser.add_argument("--out-dir", type=Path, default=Path("."))
    parser.add_argument("--max-side", type=int, default=2200, help="longest page side in pixels")
    parser.add_argument("--gray", action="store_true", help="grayscale, for faded paper")
    args = parser.parse_args()

    business, total = clean(args.business), clean(args.total)
    if not business or not total:
        parser.error("--business and --total must contain usable characters")

    pages = [load_page(path, args.max_side, args.gray) for path in args.images]
    args.out_dir.mkdir(parents=True, exist_ok=True)
    stem = f"{args.date} {business} {total}"
    output, count = args.out_dir / f"{stem}.pdf", 2
    while output.exists():
        output, count = args.out_dir / f"{stem} ({count}).pdf", count + 1
    pages[0].save(output, "PDF", save_all=True, append_images=pages[1:], resolution=200, quality=85)
    print(json.dumps({"path": str(output.resolve()), "name": output.name,
                      "pages": len(pages), "bytes": output.stat().st_size}, ensure_ascii=False))


if __name__ == "__main__":
    main()
