#!/usr/bin/env python3
"""Convert the original RGBA PNG into a compact, embedded C++ texture asset.

Uses only Python's standard library so GitHub Actions does not need Pillow.
Supports non-interlaced, 8-bit RGBA PNG files (color type 6).
"""

import argparse
import base64
import math
import struct
import zlib


PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"


def paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def read_rgba_png(path):
    data = open(path, "rb").read()
    if not data.startswith(PNG_SIGNATURE):
        raise ValueError("Input is not a PNG file")

    width = height = bit_depth = color_type = interlace = None
    idat = []
    offset = len(PNG_SIGNATURE)
    while offset + 12 <= len(data):
        length = struct.unpack(">I", data[offset:offset + 4])[0]
        kind = data[offset + 4:offset + 8]
        start = offset + 8
        end = start + length
        if end + 4 > len(data):
            raise ValueError("Truncated PNG chunk")
        payload = data[start:end]
        if kind == b"IHDR":
            width, height, bit_depth, color_type, compression, filtering, interlace = \
                struct.unpack(">IIBBBBB", payload)
            if compression != 0 or filtering != 0:
                raise ValueError("Unsupported PNG compression or filter method")
        elif kind == b"IDAT":
            idat.append(payload)
        elif kind == b"IEND":
            break
        offset = end + 4

    if not width or not height or width > 4096 or height > 4096:
        raise ValueError("PNG dimensions are missing or exceed 4096x4096")
    if bit_depth != 8 or color_type != 6 or interlace != 0:
        raise ValueError(
            "Expected a non-interlaced 8-bit RGBA PNG (color type 6)"
        )
    if not idat:
        raise ValueError("PNG contains no IDAT data")

    stride = width * 4
    decoded = zlib.decompress(b"".join(idat))
    expected = height * (stride + 1)
    if len(decoded) != expected:
        raise ValueError(
            "Unexpected decompressed PNG size: %d (expected %d)"
            % (len(decoded), expected)
        )

    pixels = bytearray(height * stride)
    pos = 0
    previous = bytearray(stride)
    for y in range(height):
        filter_type = decoded[pos]
        pos += 1
        source = decoded[pos:pos + stride]
        pos += stride
        row = bytearray(stride)
        if filter_type > 4:
            raise ValueError("Unknown PNG row filter: %d" % filter_type)
        for x, value in enumerate(source):
            left = row[x - 4] if x >= 4 else 0
            above = previous[x]
            upper_left = previous[x - 4] if x >= 4 else 0
            if filter_type == 0:
                predictor = 0
            elif filter_type == 1:
                predictor = left
            elif filter_type == 2:
                predictor = above
            elif filter_type == 3:
                predictor = (left + above) // 2
            else:
                predictor = paeth(left, above, upper_left)
            row[x] = (value + predictor) & 0xFF
        pixels[y * stride:(y + 1) * stride] = row
        previous = row
    return width, height, pixels


def resize_bilinear(src, width, height, out_width):
    out_width = min(width, out_width)
    out_height = max(1, round(height * out_width / width))
    out = bytearray(out_width * out_height * 4)

    for dy in range(out_height):
        sy = (dy + 0.5) * height / out_height - 0.5
        y0 = max(0, min(height - 1, math.floor(sy)))
        y1 = min(height - 1, y0 + 1)
        fy = max(0.0, min(1.0, sy - y0))
        for dx in range(out_width):
            sx = (dx + 0.5) * width / out_width - 0.5
            x0 = max(0, min(width - 1, math.floor(sx)))
            x1 = min(width - 1, x0 + 1)
            fx = max(0.0, min(1.0, sx - x0))
            p00 = (y0 * width + x0) * 4
            p10 = (y0 * width + x1) * 4
            p01 = (y1 * width + x0) * 4
            p11 = (y1 * width + x1) * 4
            dest = (dy * out_width + dx) * 4
            for channel in range(4):
                top = src[p00 + channel] * (1.0 - fx) + src[p10 + channel] * fx
                bottom = src[p01 + channel] * (1.0 - fx) + src[p11 + channel] * fx
                out[dest + channel] = max(
                    0, min(255, round(top * (1.0 - fy) + bottom * fy))
                )
    return out_width, out_height, out


def write_header(path, width, height, rgba):
    compressed = zlib.compress(bytes(rgba), 9)
    encoded = base64.b64encode(compressed).decode("ascii")
    lines = [
        "#pragma once",
        "#include <cstdint>",
        "namespace cjfx_embedded {",
        "inline constexpr unsigned kFaceWidth = %du;" % width,
        "inline constexpr unsigned kFaceHeight = %du;" % height,
        "inline constexpr unsigned kFaceRgbaBytes = %du;" % len(rgba),
        "inline constexpr char kFaceRgbaDeflateB64[] =",
    ]
    for start in range(0, len(encoded), 120):
        lines.append('    "%s"' % encoded[start:start + 120])
    lines += [";", "} // namespace cjfx_embedded", ""]
    with open(path, "w", encoding="utf-8", newline="\n") as stream:
        stream.write("\n".join(lines))
    return len(compressed), len(encoded)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("input_png")
    parser.add_argument("output_header")
    parser.add_argument("--max-width", type=int, default=1024)
    args = parser.parse_args()
    if args.max_width < 64 or args.max_width > 2048:
        raise ValueError("--max-width must be between 64 and 2048")

    width, height, source = read_rgba_png(args.input_png)
    out_width, out_height, rgba = resize_bilinear(
        source, width, height, args.max_width
    )
    compressed_size, encoded_size = write_header(
        args.output_header, out_width, out_height, rgba
    )
    print(
        "Embedded face ready: %dx%d RGBA, %d raw bytes, %d compressed bytes"
        % (out_width, out_height, len(rgba), compressed_size)
    )


if __name__ == "__main__":
    main()
