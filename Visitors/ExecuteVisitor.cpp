#include "ExecuteVisitor.h"
#include "Elements.h"
#include <Symbols/STClass.h>
#include <Symbols/STMethod.h>

void ExecuteVisitor::Visit(Program *program)
{
    program->main_class->Accept(this);
}

void ExecuteVisitor::Visit(MainClass *main_class)
{
    frame_pointer.push(0);
    main_class->statements->Accept(this);
}

void ExecuteVisitor::Visit(StatementList *statements)
{
    for (auto statement : statements->statements)
    {
        statement->Accept(this);
        if (returning_)
            break;
    }
}

void ExecuteVisitor::Visit(ClassDeclaration *class_declaration)
{
    throw std::runtime_error("ExecuteVisitor is forbidden to be here");
}

void ExecuteVisitor::Visit(ClassDeclarationList *class_declaration_list)
{
    throw std::runtime_error("ExecuteVisitor is forbidden to be here");
}

void ExecuteVisitor::Visit(DeclarationList *statement)
{
    throw std::runtime_error("ExecuteVisitor is forbidden to be here");
}

void ExecuteVisitor::Visit(MethodDeclaration *statement)
{
    throw std::runtime_error("ExecuteVisitor is forbidden to be here");
}

void ExecuteVisitor::Visit(FieldDeclaration *statement)
{
    throw std::runtime_error("ExecuteVisitor is forbidden to be here");
}

void ExecuteVisitor::Visit(Formal *formal)
{
    throw std::runtime_error("ExecuteVisitor is forbidden to be here");
}

void ExecuteVisitor::Visit(Assert *statement)
{
    statement->expr->Accept(this);
    if (!rax_->GetBool())
    {
        std::cerr << statement->loc << std::endl;
        throw std::runtime_error("Assert failed");
    }
}

void ExecuteVisitor::Visit(IfElse *statement)
{
    statement->expr->Accept(this);
    if (rax_->GetBool())
    {
        statement->If->Accept(this);
    }
    else if (statement->Else != nullptr)
    {
        statement->Else->Accept(this);
    }
}

void ExecuteVisitor::Visit(While *statement)
{
    statement->expr->Accept(this);
    while (rax_->GetBool())
    {
        statement->statement->Accept(this);
        statement->expr->Accept(this);
    }
}

void ExecuteVisitor::Visit(VarAssignment *statement)
{
    statement->new_value->Accept(this);
    auto new_value = rax_;
    statement->var_name->Accept(this);
    *rax_ = *new_value;
}

void ExecuteVisitor::Visit(FormalsList *formals_list)
{
    for (auto formal : formals_list->formals)
    {
        formal->Accept(this);
    }
}

void ExecuteVisitor::Visit(Print *statement)
{
    auto type = statement->expr->GetType();
    if (type != Type("int") && type != Type("bool"))
        return;
    statement->expr->Accept(this);
    if (ext_ != nullptr)
    {
        // Расширение может заменить то, что будет напечатано.
        auto text = ext_->OnPrint(rax_, type.type_name);
        CheckAbort();
        if (text)
        {
            std::cout << *text << "\n";
            return;
        }
    }
    if (type == Type("int"))
        std::cout << rax_->GetInt() << "\n";
    else
        std::cout << (rax_->GetBool() ? "True" : "False") << "\n";
}

void ExecuteVisitor::Visit(ExpressionList *statement)
{
    for (auto expr : statement->expressions)
    {
        expr->Accept(this);
    }
}

void ExecuteVisitor::Visit(ScopeBlock *statement)
{
    statement->statements->Accept(this);
}

void ExecuteVisitor::Visit(NumExpression *expression)
{
    rax_ = std::make_shared<PhysicalVariable>(expression->GetValue());
}

std::pair<int, int> GetPairOfInts(BinaryExpression *expression,
                                  ExecuteVisitor *visitor)
{
    std::pair<int, int> ans;
    expression->expr1->Accept(visitor);
    ans.first = visitor->GetRes()->GetInt();
    expression->expr2->Accept(visitor);
    ans.second = visitor->GetRes()->GetInt();
    return ans;
}

void ExecuteVisitor::Visit(AddExpression *expression)
{
    auto val = GetPairOfInts(expression, this);
    rax_ = std::make_shared<PhysicalVariable>(val.first + val.second);
}

void ExecuteVisitor::Visit(SubExpression *expression)
{
    auto val = GetPairOfInts(expression, this);
    rax_ = std::make_shared<PhysicalVariable>(val.first - val.second);
}

void ExecuteVisitor::Visit(MulExpression *expression)
{
    auto val = GetPairOfInts(expression, this);
    rax_ = std::make_shared<PhysicalVariable>(val.first * val.second);
}

void ExecuteVisitor::Visit(DivExpression *expression)
{
    auto val = GetPairOfInts(expression, this);
    if (val.second == 0)
    {
        std::cerr << expression->loc << std::endl;
        throw std::logic_error("division by zero");
    }
    rax_ = std::make_shared<PhysicalVariable>(val.first / val.second);
}

void ExecuteVisitor::Visit(ModExpression *expression)
{
    auto val = GetPairOfInts(expression, this);
    if (val.second == 0)
    {
        std::cerr << expression->loc << std::endl;
        throw std::logic_error("division by zero");
    }
    rax_ = std::make_shared<PhysicalVariable>(val.first % val.second);
}

void ExecuteVisitor::Visit(IndexExpression *expression)
{
    // inner — массив, outer — индекс (см. конструктор и грамматику).
    expression->inner->Accept(this);
    auto array = rax_;
    expression->outer->Accept(this);
    rax_ = array->GetOnIndex(rax_->GetInt());
}

std::pair<bool, bool> GetPairOfBools(BinaryExpression *expression,
                                     ExecuteVisitor *visitor)
{
    std::pair<bool, bool> ans;
    expression->expr1->Accept(visitor);
    ans.first = visitor->GetRes()->GetBool();
    expression->expr2->Accept(visitor);
    ans.second = visitor->GetRes()->GetBool();
    return ans;
}

void ExecuteVisitor::Visit(LogicalAndExpression *expression)
{
    auto val = GetPairOfBools(expression, this);
    rax_ = std::make_shared<PhysicalVariable>(val.first && val.second);
}

void ExecuteVisitor::Visit(LogicalOrExpression *expression)
{
    auto val = GetPairOfBools(expression, this);
    rax_ = std::make_shared<PhysicalVariable>(val.first || val.second);
}

void ExecuteVisitor::Visit(GreaterExpression *expression)
{
    auto val = GetPairOfInts(expression, this);
    rax_ = std::make_shared<PhysicalVariable>(val.first > val.second);
}

void ExecuteVisitor::Visit(LessExpression *expression)
{
    auto val = GetPairOfInts(expression, this);
    rax_ = std::make_shared<PhysicalVariable>(val.first < val.second);
}

void ExecuteVisitor::Visit(NotExpression *expression)
{
    expression->expr->Accept(this);
    rax_ = std::make_shared<PhysicalVariable>(!rax_->GetBool());
}

void ExecuteVisitor::Visit(TrueExpression *expression)
{
    rax_ = std::make_shared<PhysicalVariable>(true);
}

void ExecuteVisitor::Visit(FalseExpression *expression)
{
    rax_ = std::make_shared<PhysicalVariable>(false);
}

void ExecuteVisitor::Visit(ThisExpression *expression)
{
    rax_ = stack_[frame_pointer.top() - 1];
}

void ExecuteVisitor::Visit(LengthExpression *expression)
{
    expression->array_expr->Accept(this);
    rax_ = std::make_shared<PhysicalVariable>(rax_->GetLength());
}

void ExecuteVisitor::Visit(FieldInvokeExpression *expression)
{
    rax_ = stack_[frame_pointer.top() - 1]->GetField(expression->field_name);
}

void ExecuteVisitor::Visit(AllocExpression *expression)
{
    if (expression->size_expr)
    {
        expression->size_expr->Accept(this);
        int size = rax_->GetInt();
        rax_ = std::make_shared<PhysicalVariable>(expression->type, size);
    }
    else
    {
        rax_ = std::make_shared<PhysicalVariable>(expression->type);
        // For a user-defined class instance, pre-create each declared field
        // with its default value so that reads before the first write (and the
        // first read-modify-write such as `this.x = this.x + 1`) are valid.
        auto *scope = expression->GetScope();
        if (scope != nullptr)
        {
            STClass *class_ref = scope->GetClassByName(expression->type.type_name);
            if (class_ref != nullptr)
            {
                for (const auto &field : class_ref->fields)
                {
                    rax_->SetField(
                        field.first,
                        std::make_shared<PhysicalVariable>(field.second.type));
                }
            }
        }
    }
}

PhysicalVariable::PtrType ExecuteVisitor::GetRes() const { return rax_; }

void ExecuteVisitor::Visit(EqualExpression *expression)
{
    auto type = expression->expr1->GetType();
    if (type == Type("int"))
    {
        auto val = GetPairOfInts(expression, this);
        rax_ = std::make_shared<PhysicalVariable>(val.first == val.second);
    }
    else if (type == Type("bool"))
    {
        auto val = GetPairOfBools(expression, this);
        rax_ = std::make_shared<PhysicalVariable>(val.first == val.second);
    }
    else
    {
        expression->expr1->Accept(this);
        auto first = rax_;
        rax_ = std::make_shared<PhysicalVariable>(first == rax_);
    }
}

void ExecuteVisitor::Visit(Return *statement)
{
    statement->expr->Accept(this);
    returning_ = true;
}

void ExecuteVisitor::Visit(MethodInvocation *statement)
{
    size_t args_count = statement->arguments == nullptr
                            ? 0
                            : statement->arguments->expressions.size();
    if (statement->arguments != nullptr)
    {
        for (auto expr : statement->arguments->expressions)
        {
            expr->Accept(this);
            stack_.push_back(rax_);
        }
    }
    statement->class_expr->Accept(this);
    stack_.push_back(rax_);
    // Remember where this call's frame begins so we can unwind it afterwards.
    size_t frame_base = stack_.size();
    auto type = statement->class_expr->GetType();
    const STMethod *method = statement->GetScope()
                                 ->GetClassByName(type.type_name)
                                 ->FindMethodByName(statement->method_name);

    // --- хук on_call: расширение видит вызов и может его подменить ---
    CallInfo call;
    if (ext_ != nullptr)
    {
        call.class_name = type.type_name;
        call.method_name = statement->method_name;
        call.depth = depth_;
        call.line = static_cast<int>(statement->Statement::loc.begin.line);
        for (size_t i = 0; i < args_count; ++i)
            call.args.push_back(stack_[frame_base - 1 - args_count + i]);
        for (const auto &arg : method->arguments)
            call.arg_names.push_back(arg.GetName());

        auto replaced = ext_->OnCall(call);
        CheckAbort();
        if (replaced)
        {
            // Тело метода не выполняется: результат дало расширение.
            stack_.resize(frame_base - 1 - args_count);
            rax_ = *replaced;
            ext_->OnReturn(call, rax_);
            CheckAbort();
            return;
        }
    }

    frame_pointer.push(stack_.size());
    ++depth_;
    method->method_body->Accept(this);
    --depth_;
    frame_pointer.pop();
    returning_ = false;
    // The return value lives in rax_ (an independent shared_ptr), so it is
    // safe to drop the pushed arguments, `this`, and locals from the stack.
    // This keeps stack_ from growing without bound across (nested) calls.
    stack_.resize(frame_base - 1 - args_count);

    if (ext_ != nullptr)
    {
        ext_->OnReturn(call, rax_);
        CheckAbort();
    }
}

void ExecuteVisitor::CheckAbort() const
{
    if (ext_ != nullptr && ext_->AbortRequested())
        throw std::runtime_error("остановлено расширением: " +
                                 ext_->AbortMessage());
}

void ExecuteVisitor::Visit(LocalVarDeclaration *statement)
{
    stack_.push_back(std::make_shared<PhysicalVariable>(statement->type));
}

void ExecuteVisitor::Visit(IdentExpression *expression)
{
    size_t ind =
        frame_pointer.top() +
        expression->GetScope()->GetOffsetOfVariable(expression->var_name);
    rax_ = stack_[ind];
}
