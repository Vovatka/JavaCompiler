#ifndef JAVACOMPILER_EXTENSIONMANAGER_H
#define JAVACOMPILER_EXTENSIONMANAGER_H

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <Symbols/PhysicalVariable.h>

struct lua_State;

struct CallInfo {
  std::string class_name;
  std::string method_name;
  std::vector<std::string> arg_names;
  std::vector<PhysicalVariable::PtrType> args;
  int depth = 0;
  int line = 0;
};

class ExtensionManager {
public:
  explicit ExtensionManager(std::vector<std::string> paths);
  ~ExtensionManager();

  ExtensionManager(const ExtensionManager &) = delete;
  ExtensionManager &operator=(const ExtensionManager &) = delete;

  bool Reload(bool force = false);

  bool Empty() const { return extensions_.empty(); }

  void OnStart(const std::string &file);

  std::optional<PhysicalVariable::PtrType> OnCall(const CallInfo &call);
  void OnReturn(const CallInfo &call, const PhysicalVariable::PtrType &res);

  std::optional<std::string> OnPrint(const PhysicalVariable::PtrType &value,
                                     const std::string &type);
  void OnFinish(bool ok, const std::string &error);

  bool AbortRequested() const { return abort_requested_; }
  const std::string &AbortMessage() const { return abort_message_; }
  void RequestAbort(const std::string &msg);
  void ResetRun();

private:
  struct Extension {
    std::string path;
    std::string name;
    std::filesystem::file_time_type mtime{};
    lua_State *L = nullptr;
    int table_ref = -1;
    bool broken = false;
  };

  std::vector<std::string> CollectFiles() const;
  void Load(Extension &ext);
  void Close(Extension &ext);
  bool PushHook(Extension &ext, const char *hook);
  bool Invoke(Extension &ext, const char *hook, int nargs, int nresults);
  void PushCall(lua_State *L, const CallInfo &call);

  std::vector<std::string> paths_;
  std::vector<std::unique_ptr<Extension>> extensions_;
  std::chrono::steady_clock::time_point last_check_{};
  bool abort_requested_ = false;
  std::string abort_message_;
};

#endif
