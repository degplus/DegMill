// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <string>
#include <vector>
#include <map>
#include <cstdint>
#include <stdexcept>
#include "miniz/miniz.h"

namespace degmill::core {

class DegPackage {
public:
    DegPackage() = default;
    ~DegPackage() = default;

    void addEntry(const std::string& path, const std::string& text) {
        m_entries[path] = std::vector<uint8_t>(text.begin(), text.end());
    }

    void addEntry(const std::string& path, const std::vector<uint8_t>& data) {
        m_entries[path] = data;
    }

    [[nodiscard]] bool hasEntry(const std::string& path) const {
        return m_entries.find(path) != m_entries.end();
    }

    [[nodiscard]] std::string getTextEntry(const std::string& path) const {
        auto it = m_entries.find(path);
        if (it == m_entries.end()) return "";
        return std::string(it->second.begin(), it->second.end());
    }

    [[nodiscard]] const std::vector<uint8_t>& getBinaryEntry(const std::string& path) const {
        static const std::vector<uint8_t> empty;
        auto it = m_entries.find(path);
        if (it == m_entries.end()) return empty;
        return it->second;
    }

    [[nodiscard]] const std::map<std::string, std::vector<uint8_t>>& entries() const {
        return m_entries;
    }

    void clear() { m_entries.clear(); }

    bool saveToFile(const std::string& filePath) const {
        mz_zip_archive zip;
        mz_zip_zero_struct(&zip);

        if (!mz_zip_writer_init_file(&zip, filePath.c_str(), 0)) {
            return false;
        }

        for (const auto& [name, data] : m_entries) {
            if (!mz_zip_writer_add_mem(&zip, name.c_str(), data.data(), data.size(), MZ_BEST_COMPRESSION)) {
                mz_zip_writer_finalize_archive(&zip);
                mz_zip_writer_end(&zip);
                return false;
            }
        }

        mz_zip_writer_finalize_archive(&zip);
        mz_zip_writer_end(&zip);
        return true;
    }

    bool loadFromFile(const std::string& filePath) {
        mz_zip_archive zip;
        mz_zip_zero_struct(&zip);

        if (!mz_zip_reader_init_file(&zip, filePath.c_str(), 0)) {
            return false;
        }

        m_entries.clear();
        mz_uint numFiles = mz_zip_reader_get_num_files(&zip);
        for (mz_uint i = 0; i < numFiles; ++i) {
            mz_zip_archive_file_stat stat;
            if (!mz_zip_reader_file_stat(&zip, i, &stat)) continue;

            size_t size = 0;
            void* pData = mz_zip_reader_extract_file_to_heap(&zip, stat.m_filename, &size, 0);
            if (pData) {
                const uint8_t* bytePtr = static_cast<const uint8_t*>(pData);
                m_entries[stat.m_filename] = std::vector<uint8_t>(bytePtr, bytePtr + size);
                free(pData);
            }
        }

        mz_zip_reader_end(&zip);
        return true;
    }

private:
    std::map<std::string, std::vector<uint8_t>> m_entries;
};

} // namespace degmill::core
