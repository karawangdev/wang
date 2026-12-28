/// <reference types="tree-sitter-cli/dsl" />
// Tree-sitter grammar for Wang (.wg) — https://github.com/karawangdev/wang

module.exports = grammar({
  name: 'wang',

  extras: ($) => [/\s/, $.line_comment, $.block_comment],

  word: ($) => $.identifier,

  conflicts: ($) => [[$.primary_expression, $.type]],

  rules: {
    source_file: ($) => repeat($._item),

    _item: ($) =>
      choice(
        $.import_statement,
        $.function_definition,
        $.struct_definition,
        $.enum_definition,
        $.impl_block,
        $.statement
      ),

    import_statement: ($) => seq('import', $.string_literal),

    function_definition: ($) =>
      seq(
        'fn',
        field('name', $.identifier),
        field('parameters', $.parameter_list),
        optional(seq('->', field('return_type', $.type))),
        field('body', $.block)
      ),

    parameter_list: ($) =>
      seq('(', optional(seq($.parameter, repeat(seq(',', $.parameter)), optional(','))), ')'),

    parameter: ($) =>
      seq(field('name', $.identifier), ':', field('type', $.type)),

    struct_definition: ($) =>
      seq('struct', field('name', $.identifier), '{', repeat($.field_definition), '}'),

    field_definition: ($) =>
      seq(field('name', $.identifier), ':', field('type', $.type), optional(',')),

    enum_definition: ($) =>
      seq('enum', field('name', $.identifier), '{', repeat(seq($.identifier, optional(','))), '}'),

    impl_block: ($) =>
      seq('impl', field('type', $.identifier), '{', repeat($.function_definition), '}'),

    type: ($) =>
      choice(
        'i64', 'f64', 'int', 'float', 'bool', 'str', 'void',
        seq('[', $.type, ']'),
        $.identifier
      ),

    block: ($) => seq('{', repeat($.statement), '}'),

    statement: ($) =>
      choice(
        $.let_statement,
        $.var_statement,
        $.return_statement,
        $.if_statement,
        $.while_statement,
        $.for_statement,
        $.defer_statement,
        'break',
        'continue',
        $.expression_statement
      ),

    let_statement: ($) =>
      seq('let', field('name', $.identifier), optional(seq(':', field('type', $.type))), '=', field('value', $.expression)),

    var_statement: ($) =>
      seq('var', field('name', $.identifier), optional(seq(':', field('type', $.type))), '=', field('value', $.expression)),

    return_statement: ($) => prec.right(seq('return', optional($.expression))),
    defer_statement: ($) => seq('defer', $.expression),

    if_statement: ($) =>
      prec.right(
        seq(
          'if',
          field('condition', $.expression),
          field('consequence', $.block),
          optional(seq('else', field('alternative', choice($.if_statement, $.block))))
        )
      ),

    while_statement: ($) => seq('while', $.expression, $.block),
    for_statement: ($) => seq('for', $.identifier, 'in', $.expression, $.block),
    expression_statement: ($) => $.expression,

    expression: ($) =>
      choice(
        $.assignment_expression,
        $.binary_expression,
        $.unary_expression,
        $.call_expression,
        $.index_expression,
        $.field_expression,
        $.primary_expression
      ),

    assignment_expression: ($) =>
      prec.right(1, seq($.expression, choice('=', '+=', '-=', '*=', '/=', '%='), $.expression)),

    binary_expression: ($) =>
      choice(
        prec.left(2, seq($.expression, '||', $.expression)),
        prec.left(3, seq($.expression, '&&', $.expression)),
        prec.left(4, seq($.expression, choice('==', '!=', '<', '<=', '>', '>='), $.expression)),
        prec.left(5, seq($.expression, choice('+', '-'), $.expression)),
        prec.left(6, seq($.expression, choice('*', '/', '%'), $.expression)),
        prec.left(7, seq($.expression, '|>', $.expression))
      ),

    unary_expression: ($) => prec(8, seq(choice('!', '-'), $.expression)),

    call_expression: ($) =>
      prec(
        9,
        seq(
          field('function', $.expression),
          '(',
          optional(seq($.expression, repeat(seq(',', $.expression)), optional(','))),
          ')'
        )
      ),

    index_expression: ($) => prec(9, seq($.expression, '[', $.expression, ']')),
    field_expression: ($) => prec(10, seq($.expression, '.', $.identifier)),

    primary_expression: ($) =>
      choice(
        $.identifier,
        $.number_literal,
        $.string_literal,
        $.boolean_literal,
        seq('(', $.expression, ')')
      ),

    boolean_literal: (_) => choice('true', 'false'),
    number_literal: (_) => /\d+(\.\d+)?/,
    string_literal: (_) =>
      seq('"', repeat(choice(/[^"\\]+/, /\\(x[0-9A-Fa-f]{2}|["\\ntr0])/)), '"'),
    identifier: (_) => /[a-zA-Z_][a-zA-Z0-9_]*/,
    line_comment: (_) => token(seq('//', /.*/)),
    block_comment: (_) => token(seq('/*', /[^*]*\*+([^/*][^*]*\*+)*/, '/')),
  },
});
