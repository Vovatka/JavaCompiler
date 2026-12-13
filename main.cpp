#include "Extensions/ExtensionManager.h"
#include "Visitors/PrintVisitor.h"
#include "driver.hpp"

#include <chrono>
#include <filesystem>
#include <memory>
#include <thread>


namespace fs = std::filesystem;

namespace
{

void Usage(const char *self)
{
    std::cerr << "Usage: " << self
              << " <mini-java file> <output file> [--ext <file.lua|dir>]..."
                 " [--watch]\n"
                 "  --ext    подключить Lua-расширение (файл или каталог *.lua)\n"
                 "  --watch  перезапускать программу при изменении исходника\n"
                 "           или расширений, не завершая процесс\n";
}

fs::file_time_type ModificationTime(const std::string &path)
{
    // Время изменения с точностью до наносекунд: правки в пределах одной
    // секунды тоже замечаются.
    std::error_code ec;
    auto t = fs::last_write_time(path, ec);
    return ec ? fs::file_time_type{} : t;
}

int RunOnce(const std::string &source, const std::string &output,
            ExtensionManager *ext)
{
    // Новый Driver на каждый запуск: в --watch исходник мог измениться.
    auto d = std::make_unique<Driver>();
    if (d->parse(source) != 0)
        return 1;
    d->print_tree(output);
    int code = d->run(ext);
    std::cout.flush();
    return code;
}

} // namespace

int main(int argc, char **argv)
{
    std::vector<std::string> positional;
    std::vector<std::string> ext_paths;
    bool watch = false;
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--ext" && i + 1 < argc)
            ext_paths.emplace_back(argv[++i]);
        else if (arg == "--watch")
            watch = true;
        else
            positional.push_back(arg);
    }
    if (positional.size() != 2)
    {
        Usage(argv[0]);
        return EXIT_FAILURE;
    }
    const std::string &source = positional[0];
    const std::string &output = positional[1];

    std::unique_ptr<ExtensionManager> ext;
    if (!ext_paths.empty())
        ext = std::make_unique<ExtensionManager>(ext_paths);

    int code = RunOnce(source, output, ext.get());
    if (!watch)
        return code;

    // Режим наблюдения: процесс не завершается, а ждёт правок.
    auto source_mtime = ModificationTime(source);
    std::cerr << "[watch] жду изменений в " << source
              << (ext ? " и расширениях" : "") << " (Ctrl+C — выход)"
              << std::endl;
    while (true)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        bool source_changed = ModificationTime(source) != source_mtime;
        bool ext_changed = ext && ext->Reload(true);
        if (!source_changed && !ext_changed)
            continue;
        source_mtime = ModificationTime(source);
        std::cout << "\n===== перезапуск: изменён "
                  << (source_changed ? source : std::string("код расширения"))
                  << " =====" << std::endl;
        RunOnce(source, output, ext.get());
    }
}
