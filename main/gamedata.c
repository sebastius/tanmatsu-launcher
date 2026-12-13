// Game data for the WHY2025 port's repository: a project may list packages (ZIP files) under "gamedata", each with
// a URL and the folder below /sd that its paths start in. They are downloaded to the SD card and unpacked there,
// with the ROM's inflate (tinfl): ScummVM's engines from the web flasher's site, and freely shareable game data
// from the repository's GitHub release (tools/make_gamedata.py in sebastius/why2025-tanmatsu).

#include "gamedata.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "esp_log.h"
#include "esp_rom_crc.h"
#include "filesystem_utils.h"
#include "http_download.h"
#include "miniz.h"

static const char* TAG = "gamedata";

#define SD_ROOT      "/sd"
#define DOWNLOAD_DIR "/sd/.gamedata"
#define IN_CHUNK     16384

static uint32_t rd16(const uint8_t* p) {
    return p[0] | (p[1] << 8);
}

static uint32_t rd32(const uint8_t* p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

// A name from the archive is used only if it stays below the destination: no absolute paths, no "..".
static bool safe_name(const char* name) {
    if (name[0] == '/' || name[0] == '\\' || strchr(name, ':') != NULL) return false;
    const char* p = name;
    while (*p) {
        const char* end = strpbrk(p, "/\\");
        size_t      len = end ? (size_t)(end - p) : strlen(p);
        if (len == 2 && p[0] == '.' && p[1] == '.') return false;
        if (!end) break;
        p = end + 1;
    }
    return true;
}

typedef struct {
    gamedata_progress_t progress;
    const char*         text;
    uint64_t            done;
    uint64_t            total;
} progress_t;

static void report(progress_t* pr, size_t n) {
    pr->done += n;
    if (pr->progress && pr->total) pr->progress((size_t)(pr->done * 1000 / pr->total), 1000, pr->text);
}

// Copies (method 0) or inflates (method 8) csize bytes from in into out, checking size and CRC-32.
static bool extract(FILE* in, FILE* out, uint32_t method, uint32_t csize, uint32_t usize, uint32_t crc_want,
                    uint8_t* inbuf, uint8_t* dict, tinfl_decompressor* d, progress_t* pr) {
    uint32_t crc = 0, written = 0, remaining = csize;
    if (method == 0) {
        while (remaining) {
            size_t n = fread(inbuf, 1, remaining < IN_CHUNK ? remaining : IN_CHUNK, in);
            if (n == 0 || fwrite(inbuf, 1, n, out) != n) return false;
            crc = esp_rom_crc32_le(crc, inbuf, n);
            remaining -= n;
            written += n;
            report(pr, n);
        }
    } else {
        tinfl_init(d);
        size_t in_pos = 0, in_avail = 0, dict_ofs = 0;
        for (;;) {
            if (in_avail == 0 && remaining) {
                in_avail = fread(inbuf, 1, remaining < IN_CHUNK ? remaining : IN_CHUNK, in);
                if (in_avail == 0) return false;
                remaining -= in_avail;
                in_pos = 0;
                report(pr, in_avail);
            }
            size_t       in_bytes  = in_avail;
            size_t       out_bytes = TINFL_LZ_DICT_SIZE - dict_ofs;
            tinfl_status status    = tinfl_decompress(d, inbuf + in_pos, &in_bytes, dict, dict + dict_ofs, &out_bytes,
                                                      remaining ? TINFL_FLAG_HAS_MORE_INPUT : 0);
            in_pos += in_bytes;
            in_avail -= in_bytes;
            if (out_bytes) {
                if (fwrite(dict + dict_ofs, 1, out_bytes, out) != out_bytes) return false;
                crc = esp_rom_crc32_le(crc, dict + dict_ofs, out_bytes);
                written += out_bytes;
                dict_ofs = (dict_ofs + out_bytes) & (TINFL_LZ_DICT_SIZE - 1);
            }
            if (status == TINFL_STATUS_DONE) break;
            if (status < 0) return false;
            if (status == TINFL_STATUS_NEEDS_MORE_INPUT && in_avail == 0 && remaining == 0) return false;
        }
    }
    if (written != usize || crc != crc_want) {
        ESP_LOGE(TAG, "size %lu/%lu or CRC %08lx/%08lx wrong", (unsigned long)written, (unsigned long)usize,
                 (unsigned long)crc, (unsigned long)crc_want);
        return false;
    }
    return true;
}

static esp_err_t unzip(const char* zip_path, const char* dest_dir, gamedata_progress_t progress, const char* text);

esp_err_t gamedata_unzip(const char* zip_path, const char* dest_dir, gamedata_progress_t progress) {
    return unzip(zip_path, dest_dir, progress, "Unpacking");
}

static esp_err_t unzip(const char* zip_path, const char* dest_dir, gamedata_progress_t progress, const char* text) {
    FILE* in = fopen(zip_path, "rb");
    if (in == NULL) return ESP_ERR_NOT_FOUND;
    esp_err_t           res   = ESP_FAIL;
    uint8_t*            tail  = NULL;
    uint8_t*            cd    = NULL;
    uint8_t*            inbuf = malloc(IN_CHUNK);
    uint8_t*            dict  = malloc(TINFL_LZ_DICT_SIZE);
    tinfl_decompressor* d     = malloc(sizeof(tinfl_decompressor));
    char*               path  = malloc(512);
    if (!inbuf || !dict || !d || !path) {
        res = ESP_ERR_NO_MEM;
        goto done;
    }

    // End of central directory: in the last 64 KB (it may be followed by a comment).
    fseek(in, 0, SEEK_END);
    long size = ftell(in);
    long tail_len = size < 65557 ? size : 65557;
    tail          = malloc(tail_len);
    if (tail == NULL || fseek(in, size - tail_len, SEEK_SET) != 0 || fread(tail, 1, tail_len, in) != tail_len) {
        goto done;
    }
    long eocd = -1;
    for (long i = tail_len - 22; i >= 0; i--) {
        if (rd32(tail + i) == 0x06054b50) {
            eocd = i;
            break;
        }
    }
    if (eocd < 0) {
        ESP_LOGE(TAG, "%s is not a ZIP file", zip_path);
        goto done;
    }
    uint32_t count = rd16(tail + eocd + 10), cd_size = rd32(tail + eocd + 12), cd_offset = rd32(tail + eocd + 16);
    cd             = malloc(cd_size);
    if (cd == NULL || fseek(in, cd_offset, SEEK_SET) != 0 || fread(cd, 1, cd_size, in) != cd_size) goto done;

    progress_t pr = {.progress = progress, .text = text, .total = (uint64_t)size};
    uint32_t   p  = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (p + 46 > cd_size || rd32(cd + p) != 0x02014b50) goto done;
        uint32_t method = rd16(cd + p + 10), crc = rd32(cd + p + 16), csize = rd32(cd + p + 20);
        uint32_t usize = rd32(cd + p + 24), name_len = rd16(cd + p + 28), extra_len = rd16(cd + p + 30);
        uint32_t comment_len = rd16(cd + p + 32), local = rd32(cd + p + 42);
        char     name[256];
        if (name_len >= sizeof(name)) goto done;
        memcpy(name, cd + p + 46, name_len);
        name[name_len] = 0;
        p += 46 + name_len + extra_len + comment_len;

        if (!safe_name(name)) {
            ESP_LOGE(TAG, "unsafe name in archive: %s", name);
            goto done;
        }
        snprintf(path, 512, "%s/%s", dest_dir, name);
        if (name_len && name[name_len - 1] == '/') {
            fs_utils_mkdir_recursive(path, false);
            continue;
        }
        if (method != 0 && method != 8) {
            ESP_LOGE(TAG, "%s: compression method %lu", name, (unsigned long)method);
            goto done;
        }
        uint8_t lh[30];
        if (fseek(in, local, SEEK_SET) != 0 || fread(lh, 1, 30, in) != 30 || rd32(lh) != 0x04034b50) goto done;
        if (fseek(in, local + 30 + rd16(lh + 26) + rd16(lh + 28), SEEK_SET) != 0) goto done;
        if (fs_utils_mkdir_recursive(path, true) != ESP_OK) goto done;
        FILE* out = fopen(path, "wb");
        if (out == NULL) {
            ESP_LOGE(TAG, "cannot write %s", path);
            goto done;
        }
        setvbuf(out, NULL, _IOFBF, 16384);
        bool ok = extract(in, out, method, csize, usize, crc, inbuf, dict, d, &pr);
        fclose(out);
        if (!ok) {
            ESP_LOGE(TAG, "%s: damaged", name);
            unlink(path);
            goto done;
        }
    }
    res = ESP_OK;
done:
    fclose(in);
    free(tail);
    free(cd);
    free(inbuf);
    free(dict);
    free(d);
    free(path);
    return res;
}

esp_err_t gamedata_install(cJSON* package, const char* prefix, gamedata_progress_t progress) {
    cJSON* url_obj = cJSON_GetObjectItem(package, "url");
    cJSON* id_obj  = cJSON_GetObjectItem(package, "id");
    cJSON* to_obj  = cJSON_GetObjectItem(package, "unpack_to");
    if (!cJSON_IsString(url_obj) || !cJSON_IsString(id_obj) || !safe_name(id_obj->valuestring)) {
        return ESP_ERR_INVALID_ARG;
    }
    const char* unpack_to = cJSON_IsString(to_obj) ? to_obj->valuestring : "";
    if (!safe_name(unpack_to)) return ESP_ERR_INVALID_ARG;

    char zip_path[128], dest[256];
    snprintf(zip_path, sizeof(zip_path), "%s/%s.zip", DOWNLOAD_DIR, id_obj->valuestring);
    snprintf(dest, sizeof(dest), "%s%s%s", SD_ROOT, unpack_to[0] ? "/" : "", unpack_to);
    size_t dl = strlen(dest);
    if (dl > 1 && dest[dl - 1] == '/') dest[dl - 1] = 0;
    mkdir(DOWNLOAD_DIR, 0777);
    if (fs_utils_mkdir_recursive(dest, false) != ESP_OK && !fs_utils_exists(dest)) return ESP_FAIL;

    http_session_t session = http_session_begin(url_obj->valuestring);
    if (session == NULL) return ESP_ERR_NO_MEM;
    char dl_text[32], unpack_text[32];
    snprintf(dl_text, sizeof(dl_text), "%s%sDownloading", prefix ? prefix : "", prefix ? " " : "");
    snprintf(unpack_text, sizeof(unpack_text), "%s%sUnpacking", prefix ? prefix : "", prefix ? " " : "");
    http_session_set_callback(session, progress, dl_text);
    bool ok = http_session_download_file(session, url_obj->valuestring, zip_path);
    http_session_end(session);
    if (!ok) {
        ESP_LOGE(TAG, "download of %s failed", url_obj->valuestring);
        unlink(zip_path);
        return ESP_ERR_INVALID_RESPONSE;
    }
    esp_err_t res = unzip(zip_path, dest, progress, unpack_text);
    unlink(zip_path);
    rmdir(DOWNLOAD_DIR);
    return res;
}
