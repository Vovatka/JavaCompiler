#include "ExtensionManager.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <thread>

#include <lua.hpp>

namespace fs = std::filesystem;

namespace {

constexpr auto kHookTimeLimit = std::chrono::milliseconds(1000);
std::chrono::steady_clock::time_point g_hook_deadline;

void TimeLimitHook(lua_State *L, lua_Debug *) {
  if (std::chrono::steady_clock::now() > g_hook_deadline)
    luaL_error(L, "превышен лимит времени хука (%d мс)",
               static_cast<int>(kHookTimeLimit.count()));
}

fs::file_time_type ModificationTime(const std::string &path) {

  std::error_code ec;
  auto t = fs::last_write_time(path, ec);
  return ec ? fs::file_time_type{} : t;
}

ExtensionManager *Manager(lua_State *L) {
  return static_cast<ExtensionManager *>(
      lua_touserdata(L, lua_upvalueindex(1)));
}

int ApiLog(lua_State *L) {
  int n = lua_gettop(L);
  for (int i = 1; i <= n; ++i) {
    if (i > 1)
      std::cerr << '\t';
    std::cerr << luaL_tolstring(L, i, nullptr);
    lua_pop(L, 1);
  }
  std::cerr << std::endl;
  return 0;
}

int ApiSleep(lua_State *L) {
  auto ms = luaL_checkinteger(L, 1);

  g_hook_deadline += std::chrono::milliseconds(ms);
  std::this_thread::sleep_for(std::chrono::milliseconds(ms));
  return 0;
}

int ApiAbort(lua_State *L) {
  const char *msg = luaL_optstring(L, 1, "остановлено расширением");
  Manager(L)->RequestAbort(msg);
  return 0;
}

void PushValue(lua_State *L, const PhysicalVariable::PtrType &value,
               int depth = 0) {
  if (!value) {
    lua_pushnil(L);
    return;
  }
  auto v = value->GetValue();
  if (auto *i = std::get_if<int>(&v))
    lua_pushinteger(L, *i);
  else if (auto *b = std::get_if<bool>(&v))
    lua_pushboolean(L, *b);
  else if (depth > 3)
    lua_pushstring(L, "<...>");
  else if (auto *arr = std::get_if<PhysicalVariable::Array>(&v)) {
    lua_createtable(L, static_cast<int>(arr->size()), 0);
    for (size_t k = 0; k < arr->size(); ++k) {
      PushValue(L, (*arr)[k], depth + 1);
      lua_rawseti(L, -2, static_cast<lua_Integer>(k + 1));
    }
  } else if (auto *obj = std::get_if<PhysicalVariable::FieldsMap>(&v)) {
    lua_createtable(L, 0, static_cast<int>(obj->size()));
    for (const auto &[name, field] : *obj) {
      PushValue(L, field, depth + 1);
      lua_setfield(L, -2, name.c_str());
    }
  }
}

std::optional<PhysicalVariable::PtrType> ToValue(lua_State *L, int index) {
  if (lua_isinteger(L, index))
    return std::make_shared<PhysicalVariable>(
        static_cast<int>(lua_tointeger(L, index)));
  if (lua_isboolean(L, index))
    return std::make_shared<PhysicalVariable>(
        static_cast<bool>(lua_toboolean(L, index)));
  return std::nullopt;
}

} // namespace

ExtensionManager::ExtensionManager(std::vector<std::string> paths)
    : paths_(std::move(paths)) {
  Reload(true);
}

ExtensionManager::~ExtensionManager() {
  for (auto &ext : extensions_)
    Close(*ext);
}

std::vector<std::string> ExtensionManager::CollectFiles() const {
  std::vector<std::string> files;
  for (const auto &path : paths_) {
    std::error_code ec;
    if (fs::is_directory(path, ec)) {
      std::vector<std::string> in_dir;
      for (const auto &entry : fs::directory_iterator(path, ec))
        if (entry.is_regular_file() && entry.path().extension() == ".lua")
          in_dir.push_back(entry.path().string());

      std::sort(in_dir.begin(), in_dir.end());
      files.insert(files.end(), in_dir.begin(), in_dir.end());
    } else if (fs::exists(path, ec))
      files.push_back(path);
    else
      std::cerr << "[ext] не найдено: " << path << std::endl;
  }
  return files;
}

bool ExtensionManager::Reload(bool force) {
  auto now = std::chrono::steady_clock::now();
  if (!force && now - last_check_ < std::chrono::milliseconds(200))
    return false;
  last_check_ = now;

  bool changed = false;
  auto files = CollectFiles();

  for (auto it = extensions_.begin(); it != extensions_.end();) {
    if (std::find(files.begin(), files.end(), (*it)->path) == files.end()) {
      std::cerr << "[ext] выгружено: " << (*it)->name << std::endl;
      Close(**it);
      it = extensions_.erase(it);
      changed = true;
    } else
      ++it;
  }

  std::vector<std::unique_ptr<Extension>> ordered;
  for (const auto &file : files) {
    auto it = std::find_if(extensions_.begin(), extensions_.end(),
                           [&](const auto &e) { return e && e->path == file; });
    std::unique_ptr<Extension> ext;
    if (it != extensions_.end())
      ext = std::move(*it);
    else {
      ext = std::make_unique<Extension>();
      ext->path = file;
      ext->name = fs::path(file).filename().string();
    }

    auto mtime = ModificationTime(file);
    if (ext->L == nullptr && !ext->broken) {
      ext->mtime = mtime;
      Load(*ext);
      changed = true;
    } else if (mtime != ext->mtime) {
      ext->mtime = mtime;
      Close(*ext);
      Load(*ext);
      if (!ext->broken)
        std::cerr << "[ext] перезагружено: " << ext->name << std::endl;
      changed = true;
    }
    ordered.push_back(std::move(ext));
  }
  extensions_ = std::move(ordered);
  return changed;
}

void ExtensionManager::Load(Extension &ext) {
  ext.broken = false;
  lua_State *L = luaL_newstate();
  luaL_openlibs(L);
  lua_sethook(L, TimeLimitHook, LUA_MASKCOUNT, 10000);

  lua_newtable(L);
  const luaL_Reg api[] = {{"log", ApiLog},
                          {"sleep", ApiSleep},
                          {"abort", ApiAbort},
                          {nullptr, nullptr}};
  lua_pushlightuserdata(L, this);
  luaL_setfuncs(L, api, 1);
  lua_setglobal(L, "minijava");

  ext.L = L;
  g_hook_deadline = std::chrono::steady_clock::now() + kHookTimeLimit;
  if (luaL_loadfile(L, ext.path.c_str()) != LUA_OK ||
      lua_pcall(L, 0, 1, 0) != LUA_OK) {
    std::cerr << "[ext] ошибка загрузки " << ext.name << ": "
              << lua_tostring(L, -1) << std::endl;
    Close(ext);
    ext.broken = true;
    return;
  }
  if (!lua_istable(L, -1)) {
    std::cerr << "[ext] " << ext.name
              << " должен вернуть таблицу хуков (return { ... })" << std::endl;
    Close(ext);
    ext.broken = true;
    return;
  }
  ext.table_ref = luaL_ref(L, LUA_REGISTRYINDEX);
}

void ExtensionManager::Close(Extension &ext) {
  if (ext.L != nullptr)
    lua_close(ext.L);
  ext.L = nullptr;
  ext.table_ref = -1;
}

bool ExtensionManager::PushHook(Extension &ext, const char *hook) {
  if (ext.L == nullptr || ext.broken)
    return false;
  lua_rawgeti(ext.L, LUA_REGISTRYINDEX, ext.table_ref);
  lua_getfield(ext.L, -1, hook);
  lua_remove(ext.L, -2);
  if (!lua_isfunction(ext.L, -1)) {
    lua_pop(ext.L, 1);
    return false;
  }
  return true;
}

bool ExtensionManager::Invoke(Extension &ext, const char *hook, int nargs,
                              int nresults) {
  g_hook_deadline = std::chrono::steady_clock::now() + kHookTimeLimit;
  if (lua_pcall(ext.L, nargs, nresults, 0) == LUA_OK)
    return true;

  std::cerr << "[ext] ошибка в " << ext.name << ", хук " << hook << ": "
            << lua_tostring(ext.L, -1) << "\n[ext] " << ext.name
            << " отключено до следующего изменения файла" << std::endl;
  lua_pop(ext.L, 1);
  ext.broken = true;
  return false;
}

void ExtensionManager::PushCall(lua_State *L, const CallInfo &call) {
  lua_createtable(L, 0, 6);
  lua_pushstring(L, call.class_name.c_str());
  lua_setfield(L, -2, "class");
  lua_pushstring(L, call.method_name.c_str());
  lua_setfield(L, -2, "method");
  lua_pushinteger(L, call.depth);
  lua_setfield(L, -2, "depth");
  lua_pushinteger(L, call.line);
  lua_setfield(L, -2, "line");

  lua_createtable(L, static_cast<int>(call.args.size()), 0);
  for (size_t i = 0; i < call.args.size(); ++i) {
    PushValue(L, call.args[i]);
    lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
  }
  lua_setfield(L, -2, "args");

  lua_createtable(L, static_cast<int>(call.arg_names.size()), 0);
  for (size_t i = 0; i < call.arg_names.size(); ++i) {
    lua_pushstring(L, call.arg_names[i].c_str());
    lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
  }
  lua_setfield(L, -2, "arg_names");
}

void ExtensionManager::OnStart(const std::string &file) {
  for (auto &ext : extensions_) {
    if (!PushHook(*ext, "on_start"))
      continue;
    lua_pushstring(ext->L, file.c_str());
    Invoke(*ext, "on_start", 1, 0);
  }
}

std::optional<PhysicalVariable::PtrType>
ExtensionManager::OnCall(const CallInfo &call) {
  Reload();
  std::optional<PhysicalVariable::PtrType> replaced;
  for (auto &ext : extensions_) {
    if (!PushHook(*ext, "on_call"))
      continue;
    PushCall(ext->L, call);
    if (!Invoke(*ext, "on_call", 1, 1))
      continue;
    if (!replaced && !lua_isnil(ext->L, -1)) {
      replaced = ToValue(ext->L, -1);
      if (!replaced) {
        std::cerr << "[ext] " << ext->name
                  << ": on_call может вернуть только nil, int или bool"
                  << "\n[ext] " << ext->name
                  << " отключено до следующего изменения файла" << std::endl;
        ext->broken = true;
      }
    }
    lua_pop(ext->L, 1);
  }
  return replaced;
}

void ExtensionManager::OnReturn(const CallInfo &call,
                                const PhysicalVariable::PtrType &res) {
  for (auto &ext : extensions_) {
    if (!PushHook(*ext, "on_return"))
      continue;
    PushCall(ext->L, call);
    PushValue(ext->L, res);
    Invoke(*ext, "on_return", 2, 0);
  }
}

std::optional<std::string>
ExtensionManager::OnPrint(const PhysicalVariable::PtrType &value,
                          const std::string &type) {
  Reload();
  std::optional<std::string> text;
  for (auto &ext : extensions_) {
    if (!PushHook(*ext, "on_print"))
      continue;
    PushValue(ext->L, value);
    lua_pushstring(ext->L, type.c_str());
    if (!Invoke(*ext, "on_print", 2, 1))
      continue;

    if (!text && (lua_type(ext->L, -1) == LUA_TSTRING ||
                  lua_type(ext->L, -1) == LUA_TNUMBER))
      text = lua_tostring(ext->L, -1);
    lua_pop(ext->L, 1);
  }
  return text;
}

void ExtensionManager::OnFinish(bool ok, const std::string &error) {
  for (auto &ext : extensions_) {
    if (!PushHook(*ext, "on_finish"))
      continue;
    lua_pushboolean(ext->L, ok);
    if (error.empty())
      lua_pushnil(ext->L);
    else
      lua_pushstring(ext->L, error.c_str());
    Invoke(*ext, "on_finish", 2, 0);
  }
}

void ExtensionManager::RequestAbort(const std::string &msg) {
  abort_requested_ = true;
  abort_message_ = msg;
}

void ExtensionManager::ResetRun() {
  abort_requested_ = false;
  abort_message_.clear();
}
