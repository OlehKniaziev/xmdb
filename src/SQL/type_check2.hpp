#pragma once

#include <Core/Result.hpp>
#include <Core/meta.hpp>
#include <Core/util.hpp>
#include <Core/image.hpp>

#include "ast.hpp"

using ok::Allocator;
using ok::List;
using ok::Optional;
using ok::Slice;
using ok::String;
using ok::StringView;
using ok::Table;

namespace xmdb::SQL {
#define XMDB_ENUM_COLUMN_TYPES                                                 \
    X(INTEGER)                                                                 \
    X(FLOAT)                                                                   \
    X(DOUBLE)                                                                  \
    X(TEXT)                                                                    \
    X(BOOLEAN)                                                                 \
    X(PNG)

/**
 * @brief Supported types for table columns.
 */
enum class ColumnType {
#define X(type) type,
    XMDB_ENUM_COLUMN_TYPES
#undef X
};

/**
 * @brief Converts a ColumnType to its string representation.
 * @param type The column type.
 * @return The name of the column type.
 */
const char *column_type_to_string(ColumnType type);

/**
 * @brief Parses a column type from a string view.
 * @param sv The string view to parse.
 * @return The parsed ColumnType, or empty if unknown.
 */
ok::Optional<ColumnType> parse_column_type(ok::StringView sv);

/**
 * @brief Schema for a table with typed columns.
 */
struct TypedTableSchema {
    bool operator==(const TypedTableSchema &other) const;

    Slice<String> column_names; ///< Names of the columns.
    Slice<ColumnType> column_types; ///< Types of the columns.
};

#define XMDB_ENUM_TYPES                                                        \
    X(INT)                                                                     \
    X(STRING)                                                                  \
    X(PNG)                                                                     \
    X(IMAGE_CHUNK)                                                             \
    X(BOOL)                                                                    \
    X(NIL)                                                                     \
    X(TABLE)                                                                   \
    X(FLOAT)                                                                   \
    X(DOUBLE)

/**
 * @brief Supported SQL data types.
 */
enum class TypeKind {
#define X(type) type,
    XMDB_ENUM_TYPES
#undef X
};

struct Type {
public:
    static const Type INT;
    static const Type STRING;
    static const Type BOOL;
    static const Type NIL;
    static const Type FLOAT;
    static const Type DOUBLE;
    static const Type TEXT;
    static const Type PNG;

    Type() = delete;

    Type(TypedTableSchema schema) : m_kind{TypeKind::TABLE}, m_value{schema} {}

    static Type make_image_chunk(U32 w, U32 h, PixelFormat pf);

    bool operator==(const Type &other) const = default;
    bool operator!=(const Type &other) const = default;

    TypeKind kind() const { return m_kind; }

    const TypedTableSchema &table() const {
        OK_ASSERT(m_kind == TypeKind::TABLE);

        return m_value.as<TypedTableSchema>();
    }

private:
    constexpr Type(TypeKind kind);

    TypeKind m_kind;
    Union<TypedTableSchema> m_value;
};

/**
 * @brief Converts a ColumnType to a Type.
 * @param col_type The column type.
 * @return The corresponding data type.
 */
Type column_type_to_type(ColumnType col_type);

/**
 * @brief Checks if a type represents image data.
 * @param type The type to check.
 * @return true if it's an image type, false otherwise.
 */
bool is_image(Type type);

/**
 * @brief Checks if a column type represents image data.
 * @param type The type to check.
 * @return true if it's an image type, false otherwise.
 */
bool is_image(ColumnType type);

/**
 * @brief Gets the human-readable name of a type.
 * @param type The type.
 * @return The name string.
 */
const char *type_name(Type type);

/**
 * @brief Signature of a SQL function.
 */
struct FunctionSignature {
    Type return_type; ///< The type of the value returned by the function.
    Slice<Type> parameter_types; ///< The types of the function parameters.
};

struct TypedQuery { /* TODO */
    Query *untyped;
};

struct DatabaseSchema {
    ok::Table<StringView, TypedTableSchema> table_schemas;
};

/**
 * @brief Context for the type-checking phase.
 */
class TypingContext {
public:
    /**
     * @brief Constructs a new TypingContext.
     * @param allocator The allocator to use.
     * @param source The original SQL source.
     */
    TypingContext(Allocator *allocator, StringView source);

    Result<TypedQuery, ErrorWithSourceLocation> type_check_query(Query *query);

    Result<Type, ErrorWithSourceLocation> type_check_expr(Expr *);

    // TODO(oleh): Left only for compatibility with existing code, should be
    // removed as the `type_check_query` method returns a result.
    [[deprecated]]
    Optional<ErrorWithSourceLocation> error;

private:
    struct Scope {
        enum class Kind {
            GLOBAL,
            TABLE,
        };

        Kind kind;
        ok::Optional<const TypedTableSchema *> table_schema;
    };

    Result<TypedTableSchema, ErrorWithSourceLocation>
    lookup_table(Token where, ok::StringView name);

    Result<DatabaseSchema *, ErrorWithSourceLocation>
    lookup_db(Token where, ok::StringView name);

    Optional<Type>
    lookup_ident_in_scope(StringView ident, Scope scope);

    Optional<Type>
    lookup_ident(StringView ident);

    Result<void, ErrorWithSourceLocation>
    type_check_create_table_stmt(CreateTableStmt *);

    Result<void, ErrorWithSourceLocation> type_check_alter_stmt(AlterStmt *);

    Result<void, ErrorWithSourceLocation> type_check_insert_stmt(InsertStmt *);

    Result<void, ErrorWithSourceLocation> type_check_update_stmt(UpdateStmt *);

    Result<void, ErrorWithSourceLocation> type_check_drop_stmt(DropStmt *);

    Result<void, ErrorWithSourceLocation> type_check_delete_stmt(DeleteStmt *);

    Result<void, ErrorWithSourceLocation> type_check_use_stmt(UseStmt *);

    Result<Type, ErrorWithSourceLocation> type_check_select_expr(SelectExpr *);

    Result<Type, ErrorWithSourceLocation> type_check_call_expr(CallExpr *);

    Result<Type, ErrorWithSourceLocation>
    type_check_identifier_expr(IdentifierExpr *);

    Result<Type, ErrorWithSourceLocation> type_check_star_expr(StarExpr *);

    Result<Type, ErrorWithSourceLocation>
    type_check_binary_op_expr(BinaryOpExpr *);

    Scope current_scope() const {
        OK_ASSERT(m_scope_stack.count > 0);
        return m_scope_stack[m_scope_stack.count - 1];
    }

    auto enter_scope(Scope::Kind kind) {
        OK_ASSERT(kind != Scope::Kind::TABLE);
        m_scope_stack.push(Scope{.kind = kind, .table_schema = {}});
        return ScopeGuard{[this]() { m_scope_stack.pop(); }};
    }

    auto enter_scope(const TypedTableSchema *table_schema) {
        m_scope_stack.push(Scope{.kind = Scope::Kind::TABLE,
                                 .table_schema = table_schema});
        return ScopeGuard{[this]() { m_scope_stack.pop(); }};
    }

    ok::Allocator *m_allocator;
    DatabaseSchema *m_current_db_schema;
    ok::Table<StringView, DatabaseSchema *> m_db_schemas;
    ok::List<Scope> m_scope_stack;
    StringView m_source;
};
}; // namespace xmdb::SQL
