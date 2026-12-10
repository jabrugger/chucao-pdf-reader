#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <cstring>

// QPDF is loaded only in the read-only helper, on the first ambiguous destination.
// Use its stable C ABI; no C++ objects cross the DLL boundary.
class DestinationNullReader {
    using Data = void*;
    using Object = unsigned int;
    HMODULE library_ = nullptr;
    Data data_ = nullptr;
    Data (*init_)() = nullptr;
    void (*cleanup_)(Data*) = nullptr;
    void (*silence_)(Data) = nullptr;
    void (*warnings_)(Data, int) = nullptr;
    int (*read_)(Data, const char*, const char*) = nullptr;
    int (*error_)(Data) = nullptr;
    void (*releaseAll_)(Data) = nullptr;
    Object (*root_)(Data) = nullptr;
    Object (*key_)(Data, Object, const char*) = nullptr;
    Object (*item_)(Data, Object, int) = nullptr;
    Object (*page_)(Data, size_t) = nullptr;
    int (*size_)(Data, Object) = nullptr;
    int (*isNull_)(Data, Object) = nullptr;
    int (*isArray_)(Data, Object) = nullptr;
    int (*isDict_)(Data, Object) = nullptr;
    int (*isName_)(Data, Object) = nullptr;
    int (*isString_)(Data, Object) = nullptr;
    const char* (*name_)(Data, Object) = nullptr;
    const char* (*string_)(Data, Object) = nullptr;
    size_t (*stringLength_)(Data) = nullptr;
    bool attempted_ = false;
    template<class F> bool Bind(F& target, const char* name) {
        target = reinterpret_cast<F>(GetProcAddress(library_, name)); return target != nullptr;
    }
    static std::string Utf8(const std::wstring& value) {
        int count = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
        std::string result(count, 0);
        WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), count, nullptr, nullptr);
        return result;
    }
    Object Key(Object object, const char* key) { return object && IsDict(object) ? key_(data_, object, key) : 0; }
    int Size(Object object) { return object && IsArray(object) ? size_(data_, object) : 0; }
    bool IsNull(Object object) { return !object || isNull_(data_, object); }
    bool IsArray(Object object) { return object && isArray_(data_, object); }
    bool IsDict(Object object) { return object && isDict_(data_, object); }
    bool IsName(Object object) { return object && isName_(data_, object); }
    bool IsString(Object object) { return object && isString_(data_, object); }
    Object Named(Object value) {
        if (IsDict(value)) return Key(value, "/D");
        if (IsArray(value)) return value;
        std::string wanted;
        if (IsName(value)) { wanted = name_(data_, value); if (!wanted.empty()) wanted.erase(0, 1); }
        else if (IsString(value)) { const char* text = string_(data_, value); wanted.assign(text, stringLength_(data_)); }
        else return 0;
        Object catalog = root_(data_);
        // Legacy /Dests dictionary names use the same byte strings as name-tree keys.
        Object old = Key(Key(catalog, "/Dests"), ("/" + wanted).c_str());
        if (!IsNull(old)) return IsDict(old) ? Key(old, "/D") : old;
        std::vector<Object> pending{Key(Key(catalog, "/Names"), "/Dests")};
        int visited = 0;
        while (!pending.empty() && ++visited <= 16384) {
            Object node = pending.back(); pending.pop_back();
            if (!IsDict(node)) continue;
            Object names = Key(node, "/Names");
            int n = std::min(32768, Size(names));
            for (int i = 0; i + 1 < n; i += 2) {
                Object label = item_(data_, names, i);
                if (!IsString(label)) continue;
                const char* text = string_(data_, label);
                std::string candidate(text, stringLength_(data_));
                if (candidate == wanted) {
                    Object found = item_(data_, names, i + 1);
                    return IsDict(found) ? Key(found, "/D") : found;
                }
            }
            Object kids = Key(node, "/Kids");
            n = std::min(16384, Size(kids));
            for (int i = 0; i < n && pending.size() < 16384; ++i) pending.push_back(item_(data_, kids, i));
        }
        return 0;
    }
public:
    DestinationNullReader() = default;
    DestinationNullReader(const DestinationNullReader&) = delete;
    ~DestinationNullReader() { if (data_) cleanup_(&data_); if (library_) FreeLibrary(library_); }
    bool Open(const std::wstring& path, const std::string& password) {
        if (attempted_) return data_ && !error_(data_);
        attempted_ = true;
        wchar_t exe[32768]{};
        DWORD length = GetModuleFileNameW(nullptr, exe, 32768);
        if (!length || length >= 32768) return false;
        std::wstring file(exe, length); file.resize(file.find_last_of(L"\\/") + 1);
        file += L"qpdf\\qpdf30.dll";
        library_ = LoadLibraryExW(file.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!library_) return false;
#define QPDF_BIND(member, symbol) if (!Bind(member, symbol)) return false
        QPDF_BIND(init_, "qpdf_init"); QPDF_BIND(cleanup_, "qpdf_cleanup");
        QPDF_BIND(silence_, "qpdf_silence_errors"); QPDF_BIND(warnings_, "qpdf_set_suppress_warnings");
        QPDF_BIND(read_, "qpdf_read"); QPDF_BIND(error_, "qpdf_has_error"); QPDF_BIND(root_, "qpdf_get_root");
        QPDF_BIND(releaseAll_, "qpdf_oh_release_all");
        QPDF_BIND(key_, "qpdf_oh_get_key"); QPDF_BIND(item_, "qpdf_oh_get_array_item");
        QPDF_BIND(page_, "qpdf_get_page_n"); QPDF_BIND(size_, "qpdf_oh_get_array_n_items");
        QPDF_BIND(isNull_, "qpdf_oh_is_null"); QPDF_BIND(isArray_, "qpdf_oh_is_array");
        QPDF_BIND(isDict_, "qpdf_oh_is_dictionary"); QPDF_BIND(isName_, "qpdf_oh_is_name");
        QPDF_BIND(isString_, "qpdf_oh_is_string"); QPDF_BIND(name_, "qpdf_oh_get_name");
        QPDF_BIND(string_, "qpdf_oh_get_string_value"); QPDF_BIND(stringLength_, "qpdf_get_last_string_length");
#undef QPDF_BIND
        data_ = init_(); if (!data_) return false;
        silence_(data_); warnings_(data_, 1);
        return !(read_(data_, Utf8(path).c_str(), password.c_str()) & 2) && !error_(data_);
    }
    // selector >= 0 is a link annotation index; otherwise path holds outline sibling indices.
    // Bits are raw destination-array null flags: bit 0 = first parameter, bit 1 = second.
    bool Read(int sourcePage, int selector, const std::vector<unsigned int>& path, unsigned int& mask) {
        if (!data_ || error_(data_)) return false;
        releaseAll_(data_); // Handles from earlier navigation must not accumulate.
        Object object = 0;
        if (selector >= 0) {
            object = item_(data_, Key(page_(data_, static_cast<size_t>(sourcePage)), "/Annots"), selector);
        } else {
            object = Key(root_(data_), "/Outlines");
            if (path.empty() || path.size() > 64) return false;
            for (auto sibling : path) {
                object = Key(object, "/First");
                if (sibling > 4096) return false;
                for (unsigned int i = 0; i < sibling && !IsNull(object); ++i) object = Key(object, "/Next");
                if (IsNull(object)) return false;
            }
        }
        if (!IsDict(object)) return false;
        Object action = Key(object, "/A");
        Object dest = IsNull(action) ? Key(object, "/Dest") : Key(action, "/D");
        dest = Named(dest);
        if (!IsArray(dest) || Size(dest) < 2 || error_(data_)) return false;
        mask = 0;
        for (int i = 0; i < 2; ++i) if (Size(dest) <= i + 2 || IsNull(item_(data_, dest, i + 2))) mask |= 1u << i;
        return !error_(data_);
    }
};
