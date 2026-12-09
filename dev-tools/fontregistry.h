// Copyright (c) 2026 Francesco Settembrini

// FontRegistry.h
#pragma once
#include <string>
#include <unordered_map>
#include <filesystem>


namespace maas {

    class TFontRegistry {
    public:
        static void init(const std::string& baseDir) {
            fontDir() = baseDir;
        }

        static bool registerFont(const std::string& logicalName, const std::string& ttfFileName) {
            std::filesystem::path fullPath = std::filesystem::path(fontDir()) / ttfFileName;
            if (std::filesystem::exists(fullPath) && std::filesystem::is_regular_file(fullPath)) {
                registry()[logicalName] = ttfFileName;
                return true;
            }
            return false;
        }

        // Restituisce direttamente const char* per SoFont::name.setValue(...)
        // Se il font custom non esiste, restituisce "defaultFont" (font interno nativo di Coin3D)
        static const char* resolve(const std::string& logicalName) {
            auto it = registry().find(logicalName);
            if (it != registry().end()) {
                return it->second.c_str();
            }
            return "defaultFont";
        }

    private:
        static std::string& fontDir() {
            static std::string dir;
            return dir;
        }

        static std::unordered_map<std::string, std::string>& registry() {
            static std::unordered_map<std::string, std::string> instance;
            return instance;
        }
    };

} // namespace maas
