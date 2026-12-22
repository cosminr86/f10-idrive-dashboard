// SPDX-License-Identifier: GPL-3.0-only
// write a single bounded RGBA stream with one IDAT chunk
static void be32(unsigned char *dst, unsigned value)
{
    dst[0] = value >> 24;
    dst[1] = value >> 16;
    dst[2] = value >> 8;
    dst[3] = value;
}

static int encode_image(unsigned char *png, unsigned capacity)
{
    const unsigned limit = 128u * 1024u;
    uLongf bytes;
    int status;
    if (capacity > limit)
        capacity = limit;
    bytes = capacity - 57;
    status = compress2(png + 41, &bytes, pixels, IMAGE_BYTES, Z_BEST_SPEED);
    if (status == Z_BUF_ERROR && capacity == limit) {
        bytes = capacity - 57;
        status = compress2(png + 41, &bytes, pixels, IMAGE_BYTES, Z_BEST_COMPRESSION);
    }
    if (status != Z_OK)
        return 0;
    memcpy(png, png_header, sizeof png_header);
    be32(png + 33, bytes);
    memcpy(png + 37, "IDAT", 4);
    be32(png + 41 + bytes, crc32(0, png + 37, bytes + 4));
    memcpy(png + 45 + bytes, "\0\0\0\0IEND\xae\x42\x60\x82", 12);
    return (int)bytes + 57;
}
