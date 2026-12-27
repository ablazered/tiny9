/* Loads a PNG or baseline JPEG file as gray and alpha for the image converter. */
#include <string.h>
#include "imgio.h"

int pic_load(const char *path, Pic *pic, char *err, size_t errn) {
    Buf file = {0};
    if (file_read(path, &file)) { snprintf(err, errn, "cannot read %s", path); return 2; }
    int rc = file.n > 1 && file.p[0] == 0xFF && file.p[1] == 0xD8 ? jpeg_read_gray(file.p, file.n, pic, err, errn) : file.n > 3 && !memcmp(file.p + 1, "PNG", 3) ? png_read_gray(file.p, file.n, pic, err, errn)
        : (snprintf(err, errn, "%s is not a PNG or JPEG picture (convert it first, or use tools/img2sheet.py with Pillow)", path), -1);
    buf_free(&file);
    return rc ? 1 : 0;
}
