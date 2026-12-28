"""Check the real window capture of the authorized dual-screen fixture."""

import argparse
from pathlib import Path

from PIL import Image, ImageChops


def isolate(image, channel):
    channels = image.split()
    foreground = channels[channel].point(lambda value: 255 if value >= 225 else 0)
    for index, values in enumerate(channels):
        if index != channel:
            other = values.point(lambda value: 255 if value <= 24 else 0)
            foreground = ImageChops.multiply(foreground, other)
    return foreground.getbbox(), foreground.histogram()[255]


def require(test, message):
    if not test:
        raise SystemExit(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--layout", choices=("horizontal", "vertical"), default="horizontal")
    parser.add_argument("--require-green", action="store_true")
    args = parser.parse_args()
    image = Image.open(args.capture).convert("RGB")
    red, red_pixels = isolate(image, 0)
    blue, blue_pixels = isolate(image, 2)
    green, green_pixels = isolate(image, 1)
    require(red and blue, "The window does not show both fixture backgrounds.")
    for bounds, count in ((red, red_pixels), (blue, blue_pixels)):
        width, height = bounds[2] - bounds[0], bounds[3] - bounds[1]
        require(count > 3000 and count > width * height * 0.95, "Incomplete fixture screen.")
        require(abs(width / height - 4 / 3) < 0.035, "Incorrect screen aspect ratio.")
    separated = (
        red[2] <= blue[0] if args.layout == "horizontal" else red[3] <= blue[1]
    )
    require(separated, "Unexpected screen order or layout.")
    if args.require_green:
        require(green and green_pixels > 50, "The captured frame has no green fixture square.")
        require(
            abs(green[0] - red[0]) <= 2 and abs(green[1] - red[1]) <= 2
            and green[2] <= red[2] and green[3] <= red[3],
            "The green fixture square is not in the top-left of the upper display.",
        )
    print(f"result=pass layout={args.layout} red_pixels={red_pixels} "
          f"blue_pixels={blue_pixels} green_pixels={green_pixels} "
          f"top={red} bottom={blue}")


if __name__ == "__main__":
    main()
