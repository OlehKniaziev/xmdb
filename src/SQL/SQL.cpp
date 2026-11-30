#include "SQL.hpp"

#include "Parser.hpp"
#include "type_check2.hpp"
#include "util.hpp"

namespace xmdb::SQL {
bool compile_and_type_check_source(ok::ArenaAllocator *arena,
                                   StringView source,
                                   TypedCompiledQuery *typed_query,
                                   String *error,
                                   IrContext *ir_ctx_arg) {
#if 0
    Parser parser{arena, source};

    Optional<Query> query = parser.query();
    if (!query.has_value()) {
        ErrorWithSourceLocation parser_error = parser.error.get();
        StringView error_message = parser_error.message.view();
        *error = format_error(arena, parser_error.location, error_message);
        return false;
    }

    IrContext *ir_ctx = nullptr;

    if (ir_ctx_arg == nullptr) {
        ir_ctx = arena->alloc<IrContext>();
        *ir_ctx = IrContext{arena, source};
    } else {
        ir_ctx = ir_ctx_arg;
    }

    if (!ir_compile_query(&query.value, ir_ctx, &typed_query->untyped)) {
        ErrorWithSourceLocation ir_error = ir_ctx->error.get();
        StringView error_message = ir_error.message.view();
        *error = format_error(arena, ir_error.location, error_message);
        return false;
    }

    TypingContext t_ctx{arena, source};
    auto res = t_ctx.type_check_query(&typed_query->untyped);

    if (!res) {
        ErrorWithSourceLocation typing_error = res.error();
        StringView error_message = typing_error.message.view();
        *error = format_error(arena, typing_error.location, error_message);
        return false;
    }

    *typed_query = res.ok();

    return true;
#endif // 0

    OK_UNUSED(arena);
    OK_UNUSED(source);
    OK_UNUSED(typed_query);
    OK_UNUSED(error);
    OK_UNUSED(ir_ctx_arg);

    OK_TODO();
}
} // namespace xmdb::SQL
