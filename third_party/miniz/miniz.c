#include "miniz.h"
#include <zlib.h>
#include <time.h>

#define MZ_ZIP_LOCAL_DIR_HEADER_SIG 0x04034b50
#define MZ_ZIP_CENTRAL_DIR_HEADER_SIG 0x02014b50
#define MZ_ZIP_END_OF_CENTRAL_DIR_HEADER_SIG 0x06054b50

#define MZ_READ_LE16(p) ((mz_uint16)(((const mz_uint8 *)(p))[0]) | ((mz_uint16)(((const mz_uint8 *)(p))[1]) << 8))
#define MZ_READ_LE32(p) ((mz_uint32)(((const mz_uint8 *)(p))[0]) | ((mz_uint32)(((const mz_uint8 *)(p))[1]) << 8) | \
                         ((mz_uint32)(((const mz_uint8 *)(p))[2]) << 16) | ((mz_uint32)(((const mz_uint8 *)(p))[3]) << 24))

#define MZ_WRITE_LE16(p, v) do { \
    ((mz_uint8 *)(p))[0] = (mz_uint8)((v) & 0xFF); \
    ((mz_uint8 *)(p))[1] = (mz_uint8)(((v) >> 8) & 0xFF); \
} while(0)

#define MZ_WRITE_LE32(p, v) do { \
    ((mz_uint8 *)(p))[0] = (mz_uint8)((v) & 0xFF); \
    ((mz_uint8 *)(p))[1] = (mz_uint8)(((v) >> 8) & 0xFF); \
    ((mz_uint8 *)(p))[2] = (mz_uint8)(((v) >> 16) & 0xFF); \
    ((mz_uint8 *)(p))[3] = (mz_uint8)(((v) >> 24) & 0xFF); \
} while(0)

void mz_zip_zero_struct(mz_zip_archive *pZip) {
    if (pZip) {
        memset(pZip, 0, sizeof(mz_zip_archive));
    }
}

const char *mz_zip_get_error_string(mz_zip_error err) {
    switch (err) {
        case MZ_ZIP_NO_ERROR: return "no error";
        case MZ_ZIP_FILE_OPEN_FAILED: return "file open failed";
        case MZ_ZIP_FILE_CREATE_FAILED: return "file create failed";
        case MZ_ZIP_FILE_WRITE_FAILED: return "file write failed";
        case MZ_ZIP_FILE_READ_FAILED: return "file read failed";
        case MZ_ZIP_FILE_NOT_FOUND: return "file not found";
        case MZ_ZIP_NOT_AN_ARCHIVE_FILE: return "not an archive file";
        case MZ_ZIP_INVALID_HEADER_OR_CORRUPTED: return "invalid header or corrupted";
        case MZ_ZIP_CRC_CHECK_FAILED: return "CRC check failed";
        case MZ_ZIP_DECOMPRESSION_FAILED: return "decompression failed";
        case MZ_ZIP_COMPRESSION_FAILED: return "compression failed";
        case MZ_ZIP_ALLOC_FAILED: return "allocation failed";
        default: return "unknown error";
    }
}

mz_zip_error mz_zip_get_last_error(mz_zip_archive *pZip) {
    return pZip ? pZip->m_last_error : MZ_ZIP_INVALID_PARAMETER;
}

mz_ulong mz_crc32(mz_ulong crc, const mz_uint8 *ptr, size_t buf_len) {
    return crc32(crc, ptr, (uInt)buf_len);
}

typedef struct {
    char filename[MZ_ZIP_MAX_ARCHIVE_FILENAME_SIZE];
    mz_uint32 crc32_val;
    mz_uint32 comp_size;
    mz_uint32 uncomp_size;
    mz_uint32 local_header_ofs;
    mz_uint16 method;
} mz_writer_file_record;

typedef struct {
    FILE *pFile;
    mz_uint8 *pMem;
    size_t mem_size;
    size_t mem_capacity;
    mz_writer_file_record *pFiles;
    size_t num_files;
    size_t files_capacity;
} mz_writer_state;

typedef struct {
    FILE *pFile;
    const mz_uint8 *pMem;
    size_t mem_size;
    mz_zip_archive_file_stat *pFiles;
    mz_uint32 num_files;
} mz_reader_state;

static void *mz_default_alloc(void *opaque, size_t items, size_t size) {
    (void)opaque;
    return calloc(items, size);
}

static void mz_default_free(void *opaque, void *address) {
    (void)opaque;
    free(address);
}

static void *mz_default_realloc(void *opaque, void *address, size_t items, size_t size) {
    (void)opaque;
    return realloc(address, items * size);
}

static void mz_init_allocators(mz_zip_archive *pZip) {
    if (!pZip->m_pAlloc) pZip->m_pAlloc = mz_default_alloc;
    if (!pZip->m_pFree) pZip->m_pFree = mz_default_free;
    if (!pZip->m_pRealloc) pZip->m_pRealloc = mz_default_realloc;
}

mz_bool mz_zip_writer_init(mz_zip_archive *pZip, mz_uint64 existing_allocation_size) {
    (void)existing_allocation_size;
    return mz_zip_writer_init_heap(pZip, 0, 1024);
}

mz_bool mz_zip_writer_init_file(mz_zip_archive *pZip, const char *pFilename, mz_uint64 size_to_reserve_at_beginning) {
    (void)size_to_reserve_at_beginning;
    if (!pZip || !pFilename) return MZ_FALSE;
    mz_init_allocators(pZip);

    FILE *f = fopen(pFilename, "wb+");
    if (!f) {
        pZip->m_last_error = MZ_ZIP_FILE_CREATE_FAILED;
        return MZ_FALSE;
    }

    mz_writer_state *pState = (mz_writer_state *)pZip->m_pAlloc(pZip->m_pAlloc_opaque, 1, sizeof(mz_writer_state));
    if (!pState) {
        fclose(f);
        pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
        return MZ_FALSE;
    }
    pState->pFile = f;
    pZip->m_pState = pState;
    pZip->m_zip_mode = MZ_ZIP_MODE_WRITING;
    pZip->m_archive_size = 0;
    pZip->m_total_files = 0;
    return MZ_TRUE;
}

mz_bool mz_zip_writer_init_heap(mz_zip_archive *pZip, size_t size_to_reserve_at_beginning, size_t initial_allocation_size) {
    (void)size_to_reserve_at_beginning;
    if (!pZip) return MZ_FALSE;
    mz_init_allocators(pZip);

    mz_writer_state *pState = (mz_writer_state *)pZip->m_pAlloc(pZip->m_pAlloc_opaque, 1, sizeof(mz_writer_state));
    if (!pState) {
        pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
        return MZ_FALSE;
    }

    if (initial_allocation_size < 1024) initial_allocation_size = 1024;
    pState->pMem = (mz_uint8 *)pZip->m_pAlloc(pZip->m_pAlloc_opaque, 1, initial_allocation_size);
    if (!pState->pMem) {
        pZip->m_pFree(pZip->m_pAlloc_opaque, pState);
        pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
        return MZ_FALSE;
    }
    pState->mem_capacity = initial_allocation_size;
    pState->mem_size = 0;

    pZip->m_pState = pState;
    pZip->m_zip_mode = MZ_ZIP_MODE_WRITING;
    pZip->m_archive_size = 0;
    pZip->m_total_files = 0;
    return MZ_TRUE;
}

static mz_bool mz_writer_write_bytes(mz_zip_archive *pZip, const void *pBuf, size_t size) {
    mz_writer_state *pState = (mz_writer_state *)pZip->m_pState;
    if (!pState) return MZ_FALSE;

    if (pState->pFile) {
        if (fwrite(pBuf, 1, size, pState->pFile) != size) {
            pZip->m_last_error = MZ_ZIP_FILE_WRITE_FAILED;
            return MZ_FALSE;
        }
    } else if (pState->pMem) {
        if (pState->mem_size + size > pState->mem_capacity) {
            size_t new_cap = (pState->mem_capacity * 2) + size;
            mz_uint8 *new_mem = (mz_uint8 *)pZip->m_pRealloc(pZip->m_pAlloc_opaque, pState->pMem, 1, new_cap);
            if (!new_mem) {
                pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
                return MZ_FALSE;
            }
            pState->pMem = new_mem;
            pState->mem_capacity = new_cap;
        }
        memcpy(pState->pMem + pState->mem_size, pBuf, size);
        pState->mem_size += size;
    }
    pZip->m_archive_size += size;
    return MZ_TRUE;
}

mz_bool mz_zip_writer_add_mem(mz_zip_archive *pZip, const char *pArchive_name, const void *pBuf, size_t buf_size, mz_uint level_and_flags) {
    if (!pZip || pZip->m_zip_mode != MZ_ZIP_MODE_WRITING || !pArchive_name) {
        return MZ_FALSE;
    }
    mz_writer_state *pState = (mz_writer_state *)pZip->m_pState;
    if (!pState) return MZ_FALSE;

    mz_uint level = level_and_flags & 0xF;
    if (level == 0) level = MZ_DEFAULT_LEVEL;

    // Compress using raw deflate
    mz_uint16 method = 8; // Deflate
    mz_uint32 crc = (mz_uint32)mz_crc32(0, (const mz_uint8 *)(pBuf ? pBuf : ""), buf_size);
    mz_uint8 *pCompData = NULL;
    size_t comp_size = 0;

    if (buf_size > 0) {
        z_stream strm;
        memset(&strm, 0, sizeof(strm));
        int ret = deflateInit2(&strm, (int)level, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
        if (ret != Z_OK) {
            pZip->m_last_error = MZ_ZIP_COMPRESSION_FAILED;
            return MZ_FALSE;
        }

        size_t max_comp_size = deflateBound(&strm, (uLong)buf_size);
        pCompData = (mz_uint8 *)pZip->m_pAlloc(pZip->m_pAlloc_opaque, 1, max_comp_size);
        if (!pCompData) {
            deflateEnd(&strm);
            pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
            return MZ_FALSE;
        }

        strm.next_in = (Bytef *)pBuf;
        strm.avail_in = (uInt)buf_size;
        strm.next_out = (Bytef *)pCompData;
        strm.avail_out = (uInt)max_comp_size;

        ret = deflate(&strm, Z_FINISH);
        if (ret != Z_STREAM_END) {
            deflateEnd(&strm);
            pZip->m_pFree(pZip->m_pAlloc_opaque, pCompData);
            pZip->m_last_error = MZ_ZIP_COMPRESSION_FAILED;
            return MZ_FALSE;
        }
        comp_size = strm.total_out;
        deflateEnd(&strm);
    }

    mz_uint32 local_header_ofs = (mz_uint32)pZip->m_archive_size;
    size_t fname_len = strlen(pArchive_name);
    if (fname_len > MZ_ZIP_MAX_ARCHIVE_FILENAME_SIZE - 1) fname_len = MZ_ZIP_MAX_ARCHIVE_FILENAME_SIZE - 1;

    // Write Local File Header (30 bytes)
    mz_uint8 local_hdr[30];
    MZ_WRITE_LE32(local_hdr + 0, MZ_ZIP_LOCAL_DIR_HEADER_SIG);
    MZ_WRITE_LE16(local_hdr + 4, 20); // version needed: 2.0
    MZ_WRITE_LE16(local_hdr + 6, 0x0800); // UTF-8 filename flag
    MZ_WRITE_LE16(local_hdr + 8, method);
    MZ_WRITE_LE16(local_hdr + 10, 0); // time
    MZ_WRITE_LE16(local_hdr + 12, 0); // date
    MZ_WRITE_LE32(local_hdr + 14, crc);
    MZ_WRITE_LE32(local_hdr + 18, (mz_uint32)comp_size);
    MZ_WRITE_LE32(local_hdr + 22, (mz_uint32)buf_size);
    MZ_WRITE_LE16(local_hdr + 26, (mz_uint16)fname_len);
    MZ_WRITE_LE16(local_hdr + 28, 0); // extra field len

    if (!mz_writer_write_bytes(pZip, local_hdr, sizeof(local_hdr)) ||
        !mz_writer_write_bytes(pZip, pArchive_name, fname_len) ||
        (comp_size > 0 && !mz_writer_write_bytes(pZip, pCompData, comp_size))) {
        if (pCompData) pZip->m_pFree(pZip->m_pAlloc_opaque, pCompData);
        return MZ_FALSE;
    }
    if (pCompData) pZip->m_pFree(pZip->m_pAlloc_opaque, pCompData);

    // Record file in state
    if (pState->num_files >= pState->files_capacity) {
        size_t new_cap = (pState->files_capacity == 0) ? 16 : (pState->files_capacity * 2);
        mz_writer_file_record *new_files = (mz_writer_file_record *)pZip->m_pRealloc(
            pZip->m_pAlloc_opaque, pState->pFiles, sizeof(mz_writer_file_record), new_cap);
        if (!new_files) {
            pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
            return MZ_FALSE;
        }
        pState->pFiles = new_files;
        pState->files_capacity = new_cap;
    }

    mz_writer_file_record *rec = &pState->pFiles[pState->num_files++];
    strncpy(rec->filename, pArchive_name, MZ_ZIP_MAX_ARCHIVE_FILENAME_SIZE - 1);
    rec->filename[MZ_ZIP_MAX_ARCHIVE_FILENAME_SIZE - 1] = '\0';
    rec->crc32_val = crc;
    rec->comp_size = (mz_uint32)comp_size;
    rec->uncomp_size = (mz_uint32)buf_size;
    rec->local_header_ofs = local_header_ofs;
    rec->method = method;

    pZip->m_total_files++;
    return MZ_TRUE;
}

mz_bool mz_zip_writer_add_file(mz_zip_archive *pZip, const char *pArchive_name, const char *pSrc_filename, const void *pComment, mz_uint16 comment_size, mz_uint level_and_flags) {
    (void)pComment;
    (void)comment_size;
    FILE *f = fopen(pSrc_filename, "rb");
    if (!f) return MZ_FALSE;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);

    void *pBuf = malloc(sz > 0 ? sz : 1);
    if (sz > 0 && fread(pBuf, 1, sz, f) != (size_t)sz) {
        free(pBuf);
        fclose(f);
        return MZ_FALSE;
    }
    fclose(f);

    mz_bool ok = mz_zip_writer_add_mem(pZip, pArchive_name, pBuf, (size_t)sz, level_and_flags);
    free(pBuf);
    return ok;
}

mz_bool mz_zip_writer_finalize_archive(mz_zip_archive *pZip) {
    if (!pZip || pZip->m_zip_mode != MZ_ZIP_MODE_WRITING) return MZ_FALSE;
    mz_writer_state *pState = (mz_writer_state *)pZip->m_pState;
    if (!pState) return MZ_FALSE;

    mz_uint32 central_dir_ofs = (mz_uint32)pZip->m_archive_size;
    mz_uint32 central_dir_size = 0;

    // Write Central Directory headers (46 bytes + filename)
    for (size_t i = 0; i < pState->num_files; ++i) {
        const mz_writer_file_record *rec = &pState->pFiles[i];
        size_t fname_len = strlen(rec->filename);

        mz_uint8 cd_hdr[46];
        MZ_WRITE_LE32(cd_hdr + 0, MZ_ZIP_CENTRAL_DIR_HEADER_SIG);
        MZ_WRITE_LE16(cd_hdr + 4, 20); // version made by
        MZ_WRITE_LE16(cd_hdr + 6, 20); // version needed
        MZ_WRITE_LE16(cd_hdr + 8, 0x0800); // flags
        MZ_WRITE_LE16(cd_hdr + 10, rec->method);
        MZ_WRITE_LE16(cd_hdr + 12, 0); // time
        MZ_WRITE_LE16(cd_hdr + 14, 0); // date
        MZ_WRITE_LE32(cd_hdr + 16, rec->crc32_val);
        MZ_WRITE_LE32(cd_hdr + 20, rec->comp_size);
        MZ_WRITE_LE32(cd_hdr + 24, rec->uncomp_size);
        MZ_WRITE_LE16(cd_hdr + 28, (mz_uint16)fname_len);
        MZ_WRITE_LE16(cd_hdr + 30, 0); // extra len
        MZ_WRITE_LE16(cd_hdr + 32, 0); // comment len
        MZ_WRITE_LE16(cd_hdr + 34, 0); // disk num start
        MZ_WRITE_LE16(cd_hdr + 36, 0); // internal attr
        MZ_WRITE_LE32(cd_hdr + 38, 0); // external attr
        MZ_WRITE_LE32(cd_hdr + 42, rec->local_header_ofs);

        if (!mz_writer_write_bytes(pZip, cd_hdr, sizeof(cd_hdr)) ||
            !mz_writer_write_bytes(pZip, rec->filename, fname_len)) {
            return MZ_FALSE;
        }
        central_dir_size += sizeof(cd_hdr) + fname_len;
    }

    // Write End of Central Directory Record (22 bytes)
    mz_uint8 eocd[22];
    MZ_WRITE_LE32(eocd + 0, MZ_ZIP_END_OF_CENTRAL_DIR_HEADER_SIG);
    MZ_WRITE_LE16(eocd + 4, 0); // disk number
    MZ_WRITE_LE16(eocd + 6, 0); // start disk
    MZ_WRITE_LE16(eocd + 8, (mz_uint16)pState->num_files); // entries on disk
    MZ_WRITE_LE16(eocd + 10, (mz_uint16)pState->num_files); // total entries
    MZ_WRITE_LE32(eocd + 12, central_dir_size);
    MZ_WRITE_LE32(eocd + 16, central_dir_ofs);
    MZ_WRITE_LE16(eocd + 20, 0); // comment len

    if (!mz_writer_write_bytes(pZip, eocd, sizeof(eocd))) {
        return MZ_FALSE;
    }

    pZip->m_central_directory_file_ofs = central_dir_ofs;
    pZip->m_zip_mode = MZ_ZIP_MODE_WRITING_HAS_BEEN_FINALIZED;
    return MZ_TRUE;
}

mz_bool mz_zip_writer_finalize_heap_archive(mz_zip_archive *pZip, void **ppBuf, size_t *pSize) {
    if (!mz_zip_writer_finalize_archive(pZip)) return MZ_FALSE;
    mz_writer_state *pState = (mz_writer_state *)pZip->m_pState;
    if (!pState || !pState->pMem) return MZ_FALSE;
    if (ppBuf) *ppBuf = pState->pMem;
    if (pSize) *pSize = pState->mem_size;
    return MZ_TRUE;
}

mz_bool mz_zip_writer_end(mz_zip_archive *pZip) {
    if (!pZip) return MZ_FALSE;
    mz_writer_state *pState = (mz_writer_state *)pZip->m_pState;
    if (pState) {
        if (pState->pFile) {
            fclose(pState->pFile);
            pState->pFile = NULL;
        }
        if (pState->pMem) {
            pZip->m_pFree(pZip->m_pAlloc_opaque, pState->pMem);
            pState->pMem = NULL;
        }
        if (pState->pFiles) {
            pZip->m_pFree(pZip->m_pAlloc_opaque, pState->pFiles);
            pState->pFiles = NULL;
        }
        pZip->m_pFree(pZip->m_pAlloc_opaque, pState);
        pZip->m_pState = NULL;
    }
    pZip->m_zip_mode = MZ_ZIP_MODE_INVALID;
    return MZ_TRUE;
}

/* Reader Implementation */

static mz_bool mz_reader_read_at(mz_zip_archive *pZip, mz_uint64 ofs, void *pBuf, size_t size) {
    mz_reader_state *pState = (mz_reader_state *)pZip->m_pState;
    if (!pState) return MZ_FALSE;

    if (pState->pFile) {
        if (fseek(pState->pFile, (long)ofs, SEEK_SET) != 0) return MZ_FALSE;
        return (fread(pBuf, 1, size, pState->pFile) == size) ? MZ_TRUE : MZ_FALSE;
    } else if (pState->pMem) {
        if (ofs + size > pState->mem_size) return MZ_FALSE;
        memcpy(pBuf, pState->pMem + ofs, size);
        return MZ_TRUE;
    }
    return MZ_FALSE;
}

mz_bool mz_zip_reader_init(mz_zip_archive *pZip, mz_uint64 size, mz_uint flags) {
    (void)flags;
    if (!pZip) return MZ_FALSE;
    mz_init_allocators(pZip);
    mz_reader_state *pState = (mz_reader_state *)pZip->m_pState;
    if (!pState) return MZ_FALSE;

    // Search for End of Central Directory from end of file
    if (size < 22) {
        pZip->m_last_error = MZ_ZIP_NOT_AN_ARCHIVE_FILE;
        return MZ_FALSE;
    }

    size_t search_len = (size < 65536 + 22) ? (size_t)size : (65536 + 22);
    mz_uint8 *buf = (mz_uint8 *)malloc(search_len);
    if (!buf) {
        pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
        return MZ_FALSE;
    }

    mz_uint64 search_ofs = size - search_len;
    if (!mz_reader_read_at(pZip, search_ofs, buf, search_len)) {
        free(buf);
        pZip->m_last_error = MZ_ZIP_FILE_READ_FAILED;
        return MZ_FALSE;
    }

    int eocd_pos = -1;
    for (int i = (int)search_len - 22; i >= 0; --i) {
        if (MZ_READ_LE32(buf + i) == MZ_ZIP_END_OF_CENTRAL_DIR_HEADER_SIG) {
            eocd_pos = i;
            break;
        }
    }

    if (eocd_pos < 0) {
        free(buf);
        pZip->m_last_error = MZ_ZIP_NOT_AN_ARCHIVE_FILE;
        return MZ_FALSE;
    }

    const mz_uint8 *pEocd = buf + eocd_pos;
    mz_uint32 total_entries = MZ_READ_LE16(pEocd + 10);
    mz_uint32 cd_size = MZ_READ_LE32(pEocd + 12);
    mz_uint32 cd_ofs = MZ_READ_LE32(pEocd + 16);
    free(buf);

    if (cd_ofs + cd_size > size) {
        pZip->m_last_error = MZ_ZIP_INVALID_HEADER_OR_CORRUPTED;
        return MZ_FALSE;
    }

    // Read entire central directory
    mz_uint8 *cd_buf = (mz_uint8 *)malloc(cd_size);
    if (!cd_buf) {
        pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
        return MZ_FALSE;
    }

    if (!mz_reader_read_at(pZip, cd_ofs, cd_buf, cd_size)) {
        free(cd_buf);
        pZip->m_last_error = MZ_ZIP_FILE_READ_FAILED;
        return MZ_FALSE;
    }

    pState->pFiles = (mz_zip_archive_file_stat *)pZip->m_pAlloc(pZip->m_pAlloc_opaque, total_entries, sizeof(mz_zip_archive_file_stat));
    if (!pState->pFiles && total_entries > 0) {
        free(cd_buf);
        pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
        return MZ_FALSE;
    }
    pState->num_files = total_entries;
    pZip->m_total_files = total_entries;
    pZip->m_archive_size = size;
    pZip->m_central_directory_file_ofs = cd_ofs;

    size_t cur_ofs = 0;
    for (mz_uint32 i = 0; i < total_entries; ++i) {
        if (cur_ofs + 46 > cd_size) break;
        const mz_uint8 *hdr = cd_buf + cur_ofs;
        if (MZ_READ_LE32(hdr + 0) != MZ_ZIP_CENTRAL_DIR_HEADER_SIG) break;

        mz_zip_archive_file_stat *st = &pState->pFiles[i];
        st->m_file_index = i;
        st->m_central_dir_ofs = cd_ofs + cur_ofs;
        st->m_version_made_by = MZ_READ_LE16(hdr + 4);
        st->m_version_needed = MZ_READ_LE16(hdr + 6);
        st->m_bit_flag = MZ_READ_LE16(hdr + 8);
        st->m_method = MZ_READ_LE16(hdr + 10);
        st->m_crc32 = MZ_READ_LE32(hdr + 16);
        st->m_comp_size = MZ_READ_LE32(hdr + 20);
        st->m_uncomp_size = MZ_READ_LE32(hdr + 24);
        st->m_internal_attr = MZ_READ_LE16(hdr + 36);
        st->m_external_attr = MZ_READ_LE32(hdr + 38);
        st->m_local_header_ofs = MZ_READ_LE32(hdr + 42);

        mz_uint16 fname_len = MZ_READ_LE16(hdr + 28);
        mz_uint16 extra_len = MZ_READ_LE16(hdr + 30);
        mz_uint16 comm_len = MZ_READ_LE16(hdr + 32);

        if (cur_ofs + 46 + fname_len + extra_len + comm_len > cd_size) break;

        size_t copy_fname_len = fname_len < (MZ_ZIP_MAX_ARCHIVE_FILENAME_SIZE - 1) ? fname_len : (MZ_ZIP_MAX_ARCHIVE_FILENAME_SIZE - 1);
        memcpy(st->m_filename, hdr + 46, copy_fname_len);
        st->m_filename[copy_fname_len] = '\0';
        st->m_is_directory = (fname_len > 0 && st->m_filename[fname_len - 1] == '/') ? MZ_TRUE : MZ_FALSE;
        st->m_is_supported = (st->m_method == 0 || st->m_method == 8) ? MZ_TRUE : MZ_FALSE;

        cur_ofs += 46 + fname_len + extra_len + comm_len;
    }

    free(cd_buf);
    pZip->m_zip_mode = MZ_ZIP_MODE_READING;
    return MZ_TRUE;
}

mz_bool mz_zip_reader_init_file(mz_zip_archive *pZip, const char *pFilename, mz_uint32 flags) {
    if (!pZip || !pFilename) return MZ_FALSE;
    mz_init_allocators(pZip);

    FILE *f = fopen(pFilename, "rb");
    if (!f) {
        pZip->m_last_error = MZ_ZIP_FILE_OPEN_FAILED;
        return MZ_FALSE;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (sz < 22) {
        fclose(f);
        pZip->m_last_error = MZ_ZIP_NOT_AN_ARCHIVE_FILE;
        return MZ_FALSE;
    }

    mz_reader_state *pState = (mz_reader_state *)pZip->m_pAlloc(pZip->m_pAlloc_opaque, 1, sizeof(mz_reader_state));
    if (!pState) {
        fclose(f);
        pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
        return MZ_FALSE;
    }
    pState->pFile = f;
    pZip->m_pState = pState;

    if (!mz_zip_reader_init(pZip, (mz_uint64)sz, flags)) {
        fclose(f);
        pState->pFile = NULL;
        pZip->m_pFree(pZip->m_pAlloc_opaque, pState);
        pZip->m_pState = NULL;
        return MZ_FALSE;
    }
    return MZ_TRUE;
}

mz_bool mz_zip_reader_init_mem(mz_zip_archive *pZip, const void *pMem, size_t size, mz_uint32 flags) {
    if (!pZip || !pMem || size < 22) return MZ_FALSE;
    mz_init_allocators(pZip);

    mz_reader_state *pState = (mz_reader_state *)pZip->m_pAlloc(pZip->m_pAlloc_opaque, 1, sizeof(mz_reader_state));
    if (!pState) {
        pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
        return MZ_FALSE;
    }
    pState->pMem = (const mz_uint8 *)pMem;
    pState->mem_size = size;
    pZip->m_pState = pState;

    if (!mz_zip_reader_init(pZip, size, flags)) {
        pZip->m_pFree(pZip->m_pAlloc_opaque, pState);
        pZip->m_pState = NULL;
        return MZ_FALSE;
    }
    return MZ_TRUE;
}

mz_uint32 mz_zip_reader_get_num_files(mz_zip_archive *pZip) {
    return (pZip && pZip->m_zip_mode == MZ_ZIP_MODE_READING) ? pZip->m_total_files : 0;
}

mz_bool mz_zip_reader_file_stat(mz_zip_archive *pZip, mz_uint32 file_index, mz_zip_archive_file_stat *pStat) {
    if (!pZip || pZip->m_zip_mode != MZ_ZIP_MODE_READING || !pStat) return MZ_FALSE;
    mz_reader_state *pState = (mz_reader_state *)pZip->m_pState;
    if (!pState || file_index >= pState->num_files) return MZ_FALSE;
    *pStat = pState->pFiles[file_index];
    return MZ_TRUE;
}

int mz_zip_reader_locate_file(mz_zip_archive *pZip, const char *pName, const char *pComment, mz_uint flags) {
    (void)pComment;
    (void)flags;
    if (!pZip || pZip->m_zip_mode != MZ_ZIP_MODE_READING || !pName) return -1;
    mz_reader_state *pState = (mz_reader_state *)pZip->m_pState;
    if (!pState) return -1;

    for (mz_uint32 i = 0; i < pState->num_files; ++i) {
        if (strcmp(pState->pFiles[i].m_filename, pName) == 0) {
            return (int)i;
        }
    }
    return -1;
}

mz_bool mz_zip_reader_extract_to_mem(mz_zip_archive *pZip, mz_uint32 file_index, void *pBuf, size_t buf_size, mz_uint flags) {
    (void)flags;
    if (!pZip || pZip->m_zip_mode != MZ_ZIP_MODE_READING || !pBuf) return MZ_FALSE;
    mz_reader_state *pState = (mz_reader_state *)pZip->m_pState;
    if (!pState || file_index >= pState->num_files) return MZ_FALSE;

    const mz_zip_archive_file_stat *st = &pState->pFiles[file_index];
    if (buf_size < st->m_uncomp_size) {
        pZip->m_last_error = MZ_ZIP_BUF_TOO_SMALL;
        return MZ_FALSE;
    }

    // Read local header
    mz_uint8 local_hdr[30];
    if (!mz_reader_read_at(pZip, st->m_local_header_ofs, local_hdr, 30)) {
        pZip->m_last_error = MZ_ZIP_FILE_READ_FAILED;
        return MZ_FALSE;
    }
    if (MZ_READ_LE32(local_hdr + 0) != MZ_ZIP_LOCAL_DIR_HEADER_SIG) {
        pZip->m_last_error = MZ_ZIP_INVALID_HEADER_OR_CORRUPTED;
        return MZ_FALSE;
    }

    mz_uint16 fname_len = MZ_READ_LE16(local_hdr + 26);
    mz_uint16 extra_len = MZ_READ_LE16(local_hdr + 28);
    mz_uint64 data_ofs = st->m_local_header_ofs + 30 + fname_len + extra_len;

    if (st->m_method == 0) { // Store
        if (st->m_uncomp_size > 0) {
            if (!mz_reader_read_at(pZip, data_ofs, pBuf, (size_t)st->m_uncomp_size)) {
                pZip->m_last_error = MZ_ZIP_FILE_READ_FAILED;
                return MZ_FALSE;
            }
        }
    } else if (st->m_method == 8) { // Deflate
        if (st->m_comp_size > 0) {
            mz_uint8 *comp_buf = (mz_uint8 *)malloc((size_t)st->m_comp_size);
            if (!comp_buf) {
                pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
                return MZ_FALSE;
            }
            if (!mz_reader_read_at(pZip, data_ofs, comp_buf, (size_t)st->m_comp_size)) {
                free(comp_buf);
                pZip->m_last_error = MZ_ZIP_FILE_READ_FAILED;
                return MZ_FALSE;
            }

            z_stream strm;
            memset(&strm, 0, sizeof(strm));
            int ret = inflateInit2(&strm, -MAX_WBITS);
            if (ret != Z_OK) {
                free(comp_buf);
                pZip->m_last_error = MZ_ZIP_DECOMPRESSION_FAILED;
                return MZ_FALSE;
            }

            strm.next_in = (Bytef *)comp_buf;
            strm.avail_in = (uInt)st->m_comp_size;
            strm.next_out = (Bytef *)pBuf;
            strm.avail_out = (uInt)buf_size;

            ret = inflate(&strm, Z_FINISH);
            inflateEnd(&strm);
            free(comp_buf);

            if (ret != Z_STREAM_END && ret != Z_OK) {
                pZip->m_last_error = MZ_ZIP_DECOMPRESSION_FAILED;
                return MZ_FALSE;
            }
        }
    } else {
        pZip->m_last_error = MZ_ZIP_UNSUPPORTED_METHOD;
        return MZ_FALSE;
    }

    // Verify CRC32
    mz_uint32 calc_crc = (mz_uint32)mz_crc32(0, (const mz_uint8 *)pBuf, (size_t)st->m_uncomp_size);
    if (calc_crc != st->m_crc32) {
        pZip->m_last_error = MZ_ZIP_CRC_CHECK_FAILED;
        return MZ_FALSE;
    }

    return MZ_TRUE;
}

void *mz_zip_reader_extract_to_heap(mz_zip_archive *pZip, mz_uint32 file_index, size_t *pSize, mz_uint flags) {
    if (!pZip || pZip->m_zip_mode != MZ_ZIP_MODE_READING) return NULL;
    mz_reader_state *pState = (mz_reader_state *)pZip->m_pState;
    if (!pState || file_index >= pState->num_files) return NULL;

    const mz_zip_archive_file_stat *st = &pState->pFiles[file_index];
    size_t alloc_sz = (size_t)st->m_uncomp_size;
    void *pBuf = pZip->m_pAlloc(pZip->m_pAlloc_opaque, 1, alloc_sz > 0 ? alloc_sz : 1);
    if (!pBuf) {
        pZip->m_last_error = MZ_ZIP_ALLOC_FAILED;
        return NULL;
    }

    if (!mz_zip_reader_extract_to_mem(pZip, file_index, pBuf, alloc_sz, flags)) {
        pZip->m_pFree(pZip->m_pAlloc_opaque, pBuf);
        return NULL;
    }

    if (pSize) *pSize = alloc_sz;
    return pBuf;
}

mz_bool mz_zip_reader_extract_file_to_mem(mz_zip_archive *pZip, const char *pArchive_name, void *pBuf, size_t buf_size, mz_uint flags) {
    int idx = mz_zip_reader_locate_file(pZip, pArchive_name, NULL, flags);
    if (idx < 0) {
        pZip->m_last_error = MZ_ZIP_FILE_NOT_FOUND;
        return MZ_FALSE;
    }
    return mz_zip_reader_extract_to_mem(pZip, (mz_uint32)idx, pBuf, buf_size, flags);
}

void *mz_zip_reader_extract_file_to_heap(mz_zip_archive *pZip, const char *pArchive_name, size_t *pSize, mz_uint flags) {
    int idx = mz_zip_reader_locate_file(pZip, pArchive_name, NULL, flags);
    if (idx < 0) {
        pZip->m_last_error = MZ_ZIP_FILE_NOT_FOUND;
        return NULL;
    }
    return mz_zip_reader_extract_to_heap(pZip, (mz_uint32)idx, pSize, flags);
}

mz_bool mz_zip_reader_end(mz_zip_archive *pZip) {
    if (!pZip) return MZ_FALSE;
    mz_reader_state *pState = (mz_reader_state *)pZip->m_pState;
    if (pState) {
        if (pState->pFile) {
            fclose(pState->pFile);
            pState->pFile = NULL;
        }
        if (pState->pFiles) {
            pZip->m_pFree(pZip->m_pAlloc_opaque, pState->pFiles);
            pState->pFiles = NULL;
        }
        pZip->m_pFree(pZip->m_pAlloc_opaque, pState);
        pZip->m_pState = NULL;
    }
    pZip->m_zip_mode = MZ_ZIP_MODE_INVALID;
    return MZ_TRUE;
}
