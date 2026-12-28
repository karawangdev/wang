; Wang (.wg) tree-sitter highlights

[
  "fn"
  "struct"
  "enum"
  "impl"
  "let"
  "var"
  "if"
  "else"
  "while"
  "for"
  "in"
  "match"
  "return"
  "defer"
  "break"
  "continue"
  "import"
] @keyword

[
  "i64"
  "f64"
  "int"
  "float"
  "bool"
  "str"
  "void"
] @type.builtin

(boolean_literal) @constant.builtin
(number_literal) @number
(string_literal) @string
(line_comment) @comment
(block_comment) @comment

(function_definition name: (identifier) @function)
(parameter name: (identifier) @variable.parameter)
(struct_definition name: (identifier) @type)
(enum_definition name: (identifier) @type)
(call_expression function: (identifier) @function.call)
(field_expression (identifier) @property)

[
  "->"
  "=>"
  "|>"
  "=="
  "!="
  "<="
  ">="
  "&&"
  "||"
  "+="
  "-="
  "*="
  "/="
  "%="
  "+"
  "-"
  "*"
  "/"
  "%"
  "="
  "<"
  ">"
  "!"
] @operator
