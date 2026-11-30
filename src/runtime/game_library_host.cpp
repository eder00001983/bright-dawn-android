#include "game_library_host.h"

#include <cstddef>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#if defined(__ANDROID__)
#include <sys/stat.h>

#include <cstdlib>
#include <filesystem>
#include <system_error>
#endif

namespace bd::runtime {
namespace {

using ds::u16;
using ds::u32;
using ds::u8;

const BdHostFunctions kHost = {
    BD_GAME_LIBRARY_INTERFACE,
    static_cast<std::uint32_t>(sizeof(BdHostFunctions)),
    [](ds::Cpu* c, u32 a) -> u8 { return c->rd8(a); },
    [](ds::Cpu* c, u32 a) -> u16 { return c->rd16(a); },
    [](ds::Cpu* c, u32 a) -> u32 { return c->rd32(a); },
    [](ds::Cpu* c, u32 a, u8 v) { c->wr8(a, v); },
    [](ds::Cpu* c, u32 a, u16 v) { c->wr16(a, v); },
    [](ds::Cpu* c, u32 a, u32 v) { c->wr32(a, v); },
    [](ds::Cpu* c, u32 ret) -> bool { return ds::leave_slow(*c, ret); },
    [](ds::Cpu* c, u32 address) { ds::call(*c, address); },
    [](ds::Cpu* c, u32 address) { ds::jump(*c, address); },
    [](ds::Cpu* c, u32 number, u32 return_address) { return ds::swi(*c, number, return_address); },
    [](ds::Cpu* c, int cp, int opc1, int crn, int crm, int opc2, u32 value) {
      ds::cp_write(*c, cp, opc1, crn, crm, opc2, value);
    },
    [](ds::Cpu* c, int cp, int opc1, int crn, int crm, int opc2) -> u32 {
      return ds::cp_read(*c, cp, opc1, crn, crm, opc2);
    },
    [](ds::Cpu* c, u32 address, const char* what) { ds::unhandled(*c, address, what); },
    [](ds::Cpu* c, u32 next) -> bool { return ds::interrupt(*c, next); },
};

}  // namespace

const BdHostFunctions& host_functions() { return kHost; }

std::string check_game_library(const BdGameLibrary* library, const std::string& version) {
  if (library == nullptr) return "it is for another version of the program's interface";
  if (library->interface_version != BD_GAME_LIBRARY_INTERFACE) return "it is for another version of the interface";
  if (library->cpu_size != sizeof(ds::Cpu) || library->cpu_depth_offset != offsetof(ds::Cpu, depth) ||
      library->entry_size != sizeof(TranslatedEntry))
    return "it was compiled with another layout of the processor model";
  if (library->table == nullptr) return "it has no table of translated functions";
  const std::string built_for = library->built_for != nullptr ? library->built_for : "";
  if (!version.empty() && built_for != version)
    return "it was built for Bright Dawn " + (built_for.empty() ? std::string("(unknown)") : built_for) +
           ", not " + version;
  return "";
}

const char* GameLibrary::file_name() {
#if defined(_WIN32)
  return "bright-dawn-game.dll";
#else
  return "bright-dawn-game.so";
#endif
}

GameLibrary::~GameLibrary() { close(); }

void GameLibrary::close() {
  library_ = nullptr;
  if (handle_ == nullptr) return;
#if defined(_WIN32)
  FreeLibrary(static_cast<HMODULE>(handle_));
#else
  dlclose(handle_);
#endif
  handle_ = nullptr;
}

bool GameLibrary::open(const std::filesystem::path& path, const std::string& version) {
  close();
  error_.clear();
  void* entry = nullptr;
  std::filesystem::path load_path = path;
#if defined(__ANDROID__)
  // The library is made on a computer and copied into the app's folder on
  // shared storage, from which the system will not load code. What is loaded
  // is a copy in the app's private folder (BD_ANDROID_LIB_DIR, which the
  // window program sets), made read-only. It is made again only when the
  // original is newer or another size.
  if (const char* folder = std::getenv("BD_ANDROID_LIB_DIR"); folder != nullptr && *folder != '\0') {
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const std::filesystem::path copy = std::filesystem::path(folder) / file_name();
    const auto source_time = std::filesystem::last_write_time(path, ec);
    const auto source_size = std::filesystem::file_size(path, ec);
    if (ec) {
      error_ = "it could not be read: " + ec.message();
      return false;
    }
    std::error_code copy_ec;
    const bool current = std::filesystem::is_regular_file(copy, copy_ec) &&
                         std::filesystem::file_size(copy, copy_ec) == source_size &&
                         std::filesystem::last_write_time(copy, copy_ec) >= source_time && !copy_ec;
    if (!current) {
      std::filesystem::remove(copy, ec);
      ec.clear();
      std::filesystem::copy_file(path, copy, std::filesystem::copy_options::overwrite_existing, ec);
      if (ec) {
        error_ = "it could not be copied into the app's private folder: " + ec.message();
        return false;
      }
      ::chmod(copy.c_str(), 0444);
    }
    load_path = copy;
  }
#endif
#if defined(_WIN32)
  HMODULE module = LoadLibraryW(load_path.c_str());
  if (module == nullptr) {
    error_ = "it could not be loaded (error " + std::to_string(GetLastError()) + ")";
    return false;
  }
  handle_ = module;
  entry = reinterpret_cast<void*>(GetProcAddress(module, BD_GAME_LIBRARY_ENTRY));
#else
  handle_ = dlopen(load_path.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (handle_ == nullptr) {
    const char* why = dlerror();
    error_ = std::string("it could not be loaded: ") + (why != nullptr ? why : "unknown");
    return false;
  }
  entry = dlsym(handle_, BD_GAME_LIBRARY_ENTRY);
#endif
  if (entry == nullptr) {
    error_ = "it is not a game library: it has no " BD_GAME_LIBRARY_ENTRY;
    close();
    return false;
  }
  const BdGameLibrary* library = reinterpret_cast<BdGameLibraryEntry>(entry)(&kHost);
  if (std::string problem = check_game_library(library, version); !problem.empty()) {
    error_ = problem;
    close();
    return false;
  }
  library_ = library;
  return true;
}

}  // namespace bd::runtime
