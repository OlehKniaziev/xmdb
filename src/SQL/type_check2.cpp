#include "type_check2.hpp"

namespace xmdb::SQL {
#define ERR(tok, fmt, ...)                                                     \
    do {                                                                       \
        return ErrorWithSourceLocation{                                        \
                .message = ok::String::format(m_allocator, fmt, __VA_ARGS__),  \
                .location = locate_token(m_source, (tok))};                    \
    } while (false)

const char *type_name(Type type) {
    switch (type) {
#define X(type)                                                                \
    case TYPE_##type: return #type;
        XMDB_ENUM_TYPES
#undef X
    }
}

namespace {
const char *type_name(ColumnType type) {
    switch (type) {
#define X(type)                                                                \
    case ColumnType::type: return #type;
        XMDB_ENUM_COLUMN_TYPES
#undef X
    }
}

bool is_compatible(Type type, ColumnType col_type) {
    return (type == TYPE_INT && col_type == ColumnType::INTEGER) ||
           (type == TYPE_STRING && col_type == ColumnType::TEXT) ||
           (type == TYPE_FLOAT && col_type == ColumnType::FLOAT) ||
           (type == TYPE_DOUBLE && col_type == ColumnType::DOUBLE) ||
           (is_image(type) && is_image(col_type));
}

} // namespace


ok::Optional<ColumnType> parse_column_type(ok::StringView input) {
#define X(type)                                                                \
    if (input == ok::StringView{#type}) {                                      \
        return ColumnType::type;                                               \
    }
    XMDB_ENUM_COLUMN_TYPES
#undef X

    return {};
}

Result<TypedTableSchema, ErrorWithSourceLocation>
TypingContext::lookup_table(Token where, ok::StringView name) {
    auto table_schema_opt = m_current_db_schema->table_schemas.get(name);

    if (!table_schema_opt) {
        ERR(where, "requested table " OK_SV_FMT " not found", OK_SV_ARG(name));
    }

    return table_schema_opt.get();
}

Result<DatabaseSchema *, ErrorWithSourceLocation>
TypingContext::lookup_db(Token where, ok::StringView name) {
    auto database_schema_opt = m_db_schemas.get(name);

    if (!database_schema_opt) {
        ERR(where, "requested database " OK_SV_FMT " not found",
            OK_SV_ARG(name));
    }

    return database_schema_opt.get();
}

Result<void, ErrorWithSourceLocation>
TypingContext::type_check_use_stmt(UseStmt *use) {
    EXPECT(lookup_db(use->token, use->database.view()));
    return {};
}

Result<void, ErrorWithSourceLocation>
TypingContext::type_check_insert_stmt(InsertStmt *insert) {
    auto table_schema =
            EXPECT(lookup_table(insert->token, insert->table_name.view()));

    auto expected_types = ok::List<ColumnType>::alloc(m_allocator);

    for (UZ c = 0; c < insert->columns.count; ++c) {
        auto col_name = insert->columns[c];
        UZ idx = table_schema.column_names.find_index(col_name);

        if (idx == (UZ) -1) {
            ERR(insert->token,
                "table '%s' does not have the requested column '%s'",
                insert->table_name.cstr(), col_name.cstr());
        }

        auto col_type = table_schema.column_types[idx];

        expected_types.push(col_type);
    }

    UZ values_start = 0;

    for (UZ v = 0; v < insert->values_counts.count; ++v) {
        U32 count = insert->values_counts[v];
        if (count != insert->columns.count) {
            ERR(insert->token, "expected %zu values, got %u instead",
                insert->columns.count, count);
        }

        for (UZ vv = 0; vv < count; ++vv) {
            auto *expr = insert->values[values_start + vv];
            auto type = EXPECT(type_check_expr(expr));

            auto expected = expected_types[vv];

            if (!is_compatible(type, expected)) {
                ERR(insert->token,
                    "expected a value of type %s, got %s instead",
                    type_name(expected), type_name(type));
            }
        }

        values_start += v;
    }

    return {};
}

Result<void, ErrorWithSourceLocation>
TypingContext::type_check_update_stmt(UpdateStmt *update) {
    OK_VERIFY(update->table->type == Expr::IDENT);

    auto table_name = static_cast<IdentifierExpr *>(update->table)->value;

    auto table_schema = EXPECT(lookup_table(update->token, table_name.view()));

    for (UZ i = 0; i < update->columns.count; ++i) {
        auto col = update->columns[i];
        UZ idx = table_schema.column_names.find_index(col);

        if (idx == (UZ) -1) {
            ERR(update->token, "table '%s' does not have requested column '%s'",
                table_name.cstr(), col.cstr());
        }

        auto col_type = table_schema.column_types[i];

        auto *expr = update->values[i];

        auto expr_type = EXPECT(type_check_expr(expr));
        if (!is_compatible(expr_type, col_type)) {
            ERR(update->token,
                "expected a value of type '%s', got type '%s' instead",
                type_name(col_type), type_name(expr_type));
        }
    }

    return {};
}

Result<void, ErrorWithSourceLocation>
TypingContext::type_check_delete_stmt(DeleteStmt *delete_stmt) {
    if (delete_stmt->filter) {
        OK_TODO();
    }

    OK_VERIFY(delete_stmt->table->type == Expr::Type::IDENT);

    auto table_name = static_cast<IdentifierExpr *>(delete_stmt->table)->value;

    auto table = EXPECT(lookup_table(delete_stmt->token, table_name.view()));

    (void) table;

    return {};
}

Result<void, ErrorWithSourceLocation>
TypingContext::type_check_drop_stmt(DropStmt *drop_stmt) {
    switch (drop_stmt->target) {
    case DropStmt::Target::DATABASE: {
        auto db = EXPECT(lookup_db(drop_stmt->token, drop_stmt->name.view()));
        (void) db;
        break;
    }
    case DropStmt::Target::TABLE: {
        auto table =
                EXPECT(lookup_table(drop_stmt->token, drop_stmt->name.view()));
        (void) table;
        break;
    }
    }

    return {};
}

Result<void, ErrorWithSourceLocation>
TypingContext::type_check_alter_stmt(AlterStmt *alter_stmt) {
    switch (alter_stmt->target) {
    case AlterStmt::Target::USER: {
        auto *alter_user = static_cast<AlterUserStmt *>(alter_stmt);

        for (UZ set_clause_idx = 0;
             set_clause_idx < alter_user->set_clauses.count; ++set_clause_idx) {
            auto set_clause = alter_user->set_clauses[set_clause_idx];
            auto expr_type = EXPECT(type_check_expr(set_clause.value));
            (void) expr_type;
        }

        break;
    }
    }

    return {};
}

Result<void, ErrorWithSourceLocation>
TypingContext::type_check_create_table_stmt(CreateTableStmt *create_table) {
    auto column_types = List<ColumnType>::alloc(
            m_allocator, create_table->column_names.count);

    for (UZ column_idx = 0; column_idx < create_table->column_names.count;
         ++column_idx) {
        auto column_name = create_table->column_names[column_idx];

        UZ duplicate_idx = create_table->column_names.slice(column_idx + 1)
                                   .find_index(column_name);

        if (duplicate_idx != (UZ) -1) {
            ERR(create_table->token, "duplicate column '%s'",
                column_name.cstr());
        }

        auto column_type_str = create_table->column_types[column_idx];

        auto column_type_opt = parse_column_type(column_type_str.view());
        if (!column_type_opt) {
            ERR(create_table->token, "'%s' is not a valid column type",
                column_type_str.cstr());
        }

        column_types.push(column_type_opt.get());
    }

    TypedTableSchema table_schema = {
            .column_names = create_table->column_names.slice(),
            .column_types = column_types.slice(),
    };

    m_current_db_schema->table_schemas.put(create_table->name.view(),
                                           table_schema);

    return {};
}


Result<TypedQuery, ErrorWithSourceLocation>
TypingContext::type_check_query(Query *query) {
    for (UZ i = 0; i < query->stmts.count; ++i) {
        Stmt *stmt = query->stmts[i];

        switch (stmt->type) {
        case Stmt::USE: {
            EXPECT(type_check_use_stmt(static_cast<UseStmt *>(stmt)));
            break;
        }
        case Stmt::INSERT: {
            EXPECT(type_check_insert_stmt(static_cast<InsertStmt *>(stmt)));
            break;
        }
        case Stmt::UPDATE: {
            EXPECT(type_check_update_stmt(static_cast<UpdateStmt *>(stmt)));
            break;
        }
        case Stmt::DELETE: {
            EXPECT(type_check_delete_stmt(static_cast<DeleteStmt *>(stmt)));
            break;
        }
        case Stmt::DROP: {
            EXPECT(type_check_drop_stmt(static_cast<DropStmt *>(stmt)));
            break;
        }
        case Stmt::ALTER: {
            EXPECT(type_check_alter_stmt(static_cast<AlterStmt *>(stmt)));
            break;
        }
        case Stmt::CREATE: {
            auto *create_stmt = static_cast<CreateStmt *>(stmt);

            switch (create_stmt->target) {
            case CreateStmt::Target::DATABASE:
            case CreateStmt::Target::USER:     break;
            case CreateStmt::Target::TABLE:    {
                EXPECT(type_check_create_table_stmt(
                        static_cast<CreateTableStmt *>(create_stmt)));
                break;
            }
            }

            break;
        }
        case Stmt::EXPR: {
            auto *expr_stmt = static_cast<ExprStmt *>(stmt);
            auto type = EXPECT(type_check_expr(expr_stmt->expr));
            (void) type;

            break;
        }
        }
    }

    OK_TODO();
}
} // namespace xmdb::SQL
