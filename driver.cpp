#include "driver.hpp"
#include <Visitors/ExecuteVisitor.h>

Driver::Driver()
    : scanner(*this), parser(scanner, *this), trace_parsing(false),
      trace_scanning(false)
{
}

int Driver::parse(const std::string &filename)
{
    file = filename;
    std::ifstream in(filename);
    if (!in.is_open())
    {
        std::cerr << "Cannot open file: " << filename << std::endl;
        return 1;
    }
    scanner.yyrestart(&in);
    loc.initialize(&file);
    parser.set_debug_level(trace_parsing);
    scanner.set_debug(trace_scanning);
    return parser();
}

void Driver::print_tree(const std::string &filename) const
{
    PrintVisitor visitor(filename);
    program->Accept(&visitor);
}

int Driver::run(ExtensionManager *ext)
{
    SymbolTreeVisitor scope_visitor = SymbolTreeVisitor();
    try
    {
        scope_visitor.Visit(program);
    }
    catch (const std::runtime_error &e)
    {
        std::cerr << "Semantic error: " << e.what() << std::endl;
        return 1;
    }

    std::cout << "Symbol tree built" << std::endl;

    if (ext != nullptr)
    {
        ext->ResetRun();
        ext->OnStart(file);
    }
    ExecuteVisitor interpreter(ext);
    try
    {
        program->Accept(&interpreter);
    }
    catch (const std::exception &e)
    {
        std::cerr << "Runtime error: " << e.what() << std::endl;
        if (ext != nullptr)
            ext->OnFinish(false, e.what());
        return 1;
    }
    if (ext != nullptr)
        ext->OnFinish(true, "");
    return 0;
}
