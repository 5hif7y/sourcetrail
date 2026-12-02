//! Scopes and kinds from source text, for indexes that lack them.
//!
//! scip-dotnet 0.2 writes no enclosing ranges and no symbol kinds. Without
//! enclosing ranges every reference would hang from its file. For C-like
//! languages the body of a definition can be found in the text: it runs from
//! the definition's name to the matching `}` of the first `{`, or to the `;`
//! that ends a `=>` expression body or a declaration. Comments, strings
//! (with the code in the holes of interpolated strings) and character
//! literals are skipped, and so are the branches of `#if` that were not
//! compiled. The keyword before a type's name (`class`, `interface`, ...)
//! gives its kind.

use crate::writer::{Range, SymbolKind};
use std::collections::HashSet;

/// The code of a file without comments and literals: each significant
/// character with its 1-based line and column. Literals become one `"`.
pub struct Code {
    chars: Vec<(char, i32, i32)>,
}

/// Languages whose bodies are delimited by braces.
pub fn is_brace_language(language: &str) -> bool {
    matches!(
        language.to_ascii_lowercase().as_str(),
        "c#" | "csharp"
            | "java"
            | "kotlin"
            | "scala"
            | "typescript"
            | "javascript"
            | "go"
            | "dart"
            | "swift"
    )
}

/// The unit of the columns of a SCIP document (`Document.position_encoding`).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Encoding {
    /// Bytes of UTF-8 (rust-analyzer).
    Utf8,
    /// UTF-16 code units, as in LSP.
    Utf16,
    /// Unicode scalar values: what Sourcetrail stores.
    Utf32,
}

impl Encoding {
    /// From the protobuf value. Unspecified is UTF-16: scip-dotnet 0.2.16
    /// leaves the field empty and counts UTF-16 code units, as LSP does.
    pub fn of(value: i32) -> Encoding {
        match value {
            1 => Encoding::Utf8,
            3 => Encoding::Utf32,
            _ => Encoding::Utf16,
        }
    }

    fn units(self, c: char) -> usize {
        match self {
            Encoding::Utf8 => c.len_utf8(),
            Encoding::Utf16 => c.len_utf16(),
            Encoding::Utf32 => 1,
        }
    }
}

/// Converts the columns of an index into Sourcetrail's: characters (the
/// code view turns them into UTF-16 positions itself). Without the text,
/// or on ASCII lines, columns stay as they are.
pub struct Columns {
    encoding: Encoding,
    lines: Vec<String>,
}

impl Columns {
    pub fn new(encoding: Encoding, text: Option<&str>) -> Columns {
        let lines = match (encoding, text) {
            (Encoding::Utf32, _) | (_, None) => Vec::new(),
            (_, Some(t)) => t.lines().map(str::to_string).collect(),
        };
        Columns { encoding, lines }
    }

    /// The number of characters of `line` (1-based) that start before the
    /// unit offset `units`. Past the end of the line, a unit is a character.
    fn chars_before(&self, line: i32, units: i32) -> i32 {
        let Some(text) = usize::try_from(line - 1)
            .ok()
            .and_then(|l| self.lines.get(l))
        else {
            return units;
        };
        if text.is_ascii() || units <= 0 {
            return units;
        }
        let target = units as usize;
        let mut offset = 0;
        let mut count = 0;
        for c in text.chars() {
            if offset >= target {
                return count;
            }
            offset += self.encoding.units(c);
            count += 1;
        }
        count + target.saturating_sub(offset) as i32
    }

    /// A range of `to_range` (1-based, inclusive end, in index units) in
    /// characters.
    pub fn range(&self, r: Range) -> Range {
        if self.lines.is_empty() {
            return r;
        }
        let start_column = self.chars_before(r.start_line, r.start_column - 1) + 1;
        let mut end_column = self.chars_before(r.end_line, r.end_column);
        if r.end_line == r.start_line {
            end_column = end_column.max(start_column);
        } else {
            end_column = end_column.max(1);
        }
        Range {
            start_line: r.start_line,
            start_column,
            end_line: r.end_line,
            end_column,
        }
    }
}

/// A string literal being read. Interpolated strings (`$"..."`, `$@"..."`,
/// `$$"""..."""`) contain holes of code between braces, and those holes can
/// hold strings of their own, so open literals form a stack.
struct Literal {
    /// Quotes that close it: 1, or 3 or more for a raw string.
    quotes: usize,
    /// `""` is an escaped quote and `\` escapes nothing (`@"..."`).
    verbatim: bool,
    /// Braces that open a hole: 0 if not interpolated, 1 for `$"..."`, N
    /// for a raw string with N `$`.
    dollars: usize,
    /// Inside a hole: the depth of the braces of the code in it.
    hole: Option<i32>,
}

/// The word of a C# (or Swift) preprocessor directive line: `#if`, `#endif`,
/// `#region`, ...
fn directive(line: &[char]) -> Option<String> {
    let text: String = line.iter().collect();
    let rest = text.trim_start().strip_prefix('#')?;
    let word: String = rest
        .trim_start()
        .chars()
        .take_while(|c| c.is_ascii_alphabetic())
        .collect();
    const DIRECTIVES: [&str; 13] = [
        "if",
        "elif",
        "else",
        "endif",
        "region",
        "endregion",
        "pragma",
        "nullable",
        "define",
        "undef",
        "warning",
        "error",
        "line",
    ];
    DIRECTIVES.contains(&word.as_str()).then_some(word)
}

/// The lines (0-based) to leave out: directive lines, and every branch of an
/// `#if`/`#elif`/`#else` group but one. Only one branch is compiled, and
/// keeping two would count their braces twice (`#if A` `void M(Span<int> s) {`
/// `#else` `void M(int[] s) {` `#endif`). The branch kept is the one with the
/// most lines in `active` (lines the index has occurrences on: the indexer
/// only sees the compiled branch), or else the first one.
fn skipped_lines(lines: &[Vec<char>], active: &HashSet<usize>) -> Vec<bool> {
    let mut skip = vec![false; lines.len()];
    // Per open #if: its branches so far, as [start, end) line ranges.
    let mut groups: Vec<Vec<(usize, usize)>> = Vec::new();
    for (i, line) in lines.iter().enumerate() {
        let Some(word) = directive(line) else {
            continue;
        };
        skip[i] = true;
        match word.as_str() {
            "if" => groups.push(vec![(i + 1, usize::MAX)]),
            "elif" | "else" => {
                if let Some(branches) = groups.last_mut() {
                    if let Some(last) = branches.last_mut() {
                        last.1 = i;
                    }
                    branches.push((i + 1, usize::MAX));
                }
            }
            "endif" => {
                let Some(mut branches) = groups.pop() else {
                    continue;
                };
                if let Some(last) = branches.last_mut() {
                    last.1 = i;
                }
                let score =
                    |&(a, b): &(usize, usize)| (a..b).filter(|l| active.contains(l)).count();
                let keep = branches
                    .iter()
                    .enumerate()
                    .max_by_key(|(k, b)| (score(b), std::cmp::Reverse(*k)))
                    .map(|(k, _)| k)
                    .unwrap_or(0);
                for (k, &(a, b)) in branches.iter().enumerate() {
                    if k != keep {
                        for flag in &mut skip[a..b] {
                            *flag = true;
                        }
                    }
                }
            }
            _ => {}
        }
    }
    skip
}

impl Code {
    pub fn new(text: &str) -> Code {
        Code::with_active_lines(text, &HashSet::new())
    }

    /// `active` holds the 1-based lines the index has occurrences on; they
    /// choose the branch of each `#if` group (see [`skipped_lines`]).
    pub fn with_active_lines(text: &str, active: &HashSet<i32>) -> Code {
        let lines: Vec<Vec<char>> = text.lines().map(|l| l.chars().collect()).collect();
        let active: HashSet<usize> = active
            .iter()
            .filter(|&&l| l > 0)
            .map(|&l| l as usize - 1)
            .collect();
        let skip = skipped_lines(&lines, &active);
        let mut chars = Vec::new();
        let mut in_block_comment = false;
        // Literals can span lines (verbatim and raw strings) and nest
        // (strings in the holes of an interpolated string).
        let mut open: Vec<Literal> = Vec::new();
        for (li, line) in lines.iter().enumerate() {
            if skip[li] {
                continue;
            }
            let ln = li as i32 + 1;
            let mut i = 0;
            while i < line.len() {
                let c = line[i];
                let next = line.get(i + 1).copied();
                if in_block_comment {
                    if c == '*' && next == Some('/') {
                        in_block_comment = false;
                        i += 2;
                    } else {
                        i += 1;
                    }
                    continue;
                }
                if let Some(top) = open.last_mut().filter(|l| l.hole.is_none()) {
                    // Inside the text of a literal.
                    if c == '\\' && !top.verbatim && top.quotes == 1 {
                        i += 2;
                        continue;
                    }
                    if c == '"' {
                        if top.verbatim && top.quotes == 1 && next == Some('"') {
                            i += 2;
                            continue;
                        }
                        let run = line[i..].iter().take_while(|&&q| q == '"').count();
                        if run >= top.quotes {
                            i += top.quotes;
                            open.pop();
                            continue;
                        }
                        i += run;
                        continue;
                    }
                    if c == '{' && top.dollars > 0 {
                        let run = line[i..].iter().take_while(|&&q| q == '{').count();
                        // `{{` is a literal brace in `$"..."`; in a raw string
                        // a run shorter than the `$` is text.
                        let opens = if top.quotes == 1 {
                            run % 2 == 1
                        } else {
                            run >= top.dollars
                        };
                        if opens {
                            top.hole = Some(0);
                        }
                        i += run;
                        continue;
                    }
                    i += 1;
                    continue;
                }
                // Code: at the top level, or in the hole of an interpolated
                // string, where nothing is recorded but literals, comments
                // and braces still have to be followed.
                let in_hole = !open.is_empty();
                match c {
                    '/' if next == Some('/') => break,
                    '/' if next == Some('*') => {
                        in_block_comment = true;
                        i += 2;
                    }
                    '{' if in_hole => {
                        if let Some(Literal { hole: Some(d), .. }) = open.last_mut() {
                            *d += 1;
                        }
                        i += 1;
                    }
                    '}' if in_hole => {
                        let top = open.last_mut().expect("an open literal");
                        match top.hole {
                            Some(0) => {
                                top.hole = None;
                                let run = line[i..].iter().take_while(|&&q| q == '}').count();
                                i += if top.quotes == 1 {
                                    1
                                } else {
                                    run.min(top.dollars)
                                };
                            }
                            Some(d) => {
                                top.hole = Some(d - 1);
                                i += 1;
                            }
                            None => i += 1,
                        }
                    }
                    '"' | '`' => {
                        let run = line[i..].iter().take_while(|&&q| q == c).count();
                        let quotes = if run >= 3 { run } else { 1 };
                        // The prefix: `@` and `$` (repeated for raw
                        // interpolated strings), in either order.
                        let prefix: Vec<char> = line[..i]
                            .iter()
                            .rev()
                            .take_while(|&&p| p == '@' || p == '$')
                            .copied()
                            .collect();
                        let verbatim = prefix.contains(&'@');
                        let dollars = prefix.iter().filter(|&&p| p == '$').count();
                        if !in_hole {
                            chars.push(('"', ln, i as i32 + 1));
                        }
                        i += quotes;
                        if c == '`' {
                            // Template literals end at the next backtick.
                            if let Some(end) = line[i..].iter().position(|&q| q == '`') {
                                i += end + 1;
                            } else {
                                i = line.len();
                            }
                        } else {
                            open.push(Literal {
                                quotes,
                                verbatim,
                                dollars,
                                hole: None,
                            });
                        }
                    }
                    '\'' => {
                        // A character literal: 'x', '\n', 'A'.
                        let mut j = i + 1;
                        if line.get(j) == Some(&'\\') {
                            j += 2;
                        }
                        while j < line.len() && line[j] != '\'' && j - i < 12 {
                            j += 1;
                        }
                        if !in_hole {
                            chars.push(('"', ln, i as i32 + 1));
                        }
                        i = j + 1;
                    }
                    c if c.is_whitespace() => i += 1,
                    _ => {
                        if !in_hole {
                            chars.push((c, ln, i as i32 + 1));
                        }
                        i += 1;
                    }
                }
            }
            // A regular string does not continue on the next line.
            while open
                .last()
                .is_some_and(|l| l.quotes == 1 && !l.verbatim && l.hole.is_none())
            {
                open.pop();
            }
        }
        Code { chars }
    }

    /// Index of the first significant character after `range`.
    fn after(&self, range: &Range) -> usize {
        let end = (range.end_line, range.end_column);
        self.chars.partition_point(|&(_, l, c)| (l, c) <= end)
    }

    /// The body of the definition named at `token`: up to the matching `}`
    /// of the first `{`, or to the `;` that ends an expression body or a
    /// declaration. None if neither is found.
    pub fn scope(&self, token: &Range) -> Option<Range> {
        let mut i = self.after(token);
        let mut parens = 0i32;
        let mut expression_body = false;
        while i < self.chars.len() {
            let (c, l, col) = self.chars[i];
            match c {
                '(' | '[' => parens += 1,
                ')' | ']' => parens -= 1,
                '=' if parens == 0 && self.chars.get(i + 1).is_some_and(|n| n.0 == '>') => {
                    expression_body = true;
                    i += 1;
                }
                '{' if parens == 0 && !expression_body => {
                    let end = self.matching_brace(i)?;
                    let (_, el, ec) = self.chars[end];
                    return Some(Range {
                        start_line: token.start_line,
                        start_column: token.start_column,
                        end_line: el,
                        end_column: ec,
                    });
                }
                '{' => {
                    // A block inside an expression body (lambda, initializer).
                    i = self.matching_brace(i)?;
                }
                ';' if parens == 0 => {
                    return Some(Range {
                        start_line: token.start_line,
                        start_column: token.start_column,
                        end_line: l,
                        end_column: col,
                    });
                }
                '}' if parens == 0 => return None,
                _ => {}
            }
            i += 1;
        }
        None
    }

    fn matching_brace(&self, open: usize) -> Option<usize> {
        let mut depth = 0;
        for (j, &(c, _, _)) in self.chars.iter().enumerate().skip(open) {
            match c {
                '{' => depth += 1,
                '}' => {
                    depth -= 1;
                    if depth == 0 {
                        return Some(j);
                    }
                }
                _ => {}
            }
        }
        None
    }

    /// The kind given by the keyword before a type's name on its line:
    /// `public sealed class Square` -> Class.
    pub fn type_keyword(&self, token: &Range) -> Option<SymbolKind> {
        let start = (token.start_line, token.start_column);
        let first = self
            .chars
            .partition_point(|&(_, l, _)| l < token.start_line);
        let end = self.chars.partition_point(|&(_, l, c)| (l, c) < start);
        let before: String = self.chars[first..end].iter().map(|&(c, _, _)| c).collect();
        // Words are glued together without whitespace; look at the last
        // keyword that ends the prefix.
        const KEYWORDS: [(&str, SymbolKind); 9] = [
            ("interface", SymbolKind::Interface),
            ("class", SymbolKind::Class),
            ("struct", SymbolKind::Struct),
            ("record", SymbolKind::Class),
            ("enum", SymbolKind::Enum),
            ("delegate", SymbolKind::Typedef),
            ("trait", SymbolKind::Interface),
            ("object", SymbolKind::Class),
            ("type", SymbolKind::Typedef),
        ];
        KEYWORDS
            .iter()
            .filter_map(|(k, kind)| before.rfind(k).map(|p| (p, k.len(), *kind)))
            .filter(|(p, len, _)| {
                p + len == before.len() || before[p + len..].starts_with("struct")
            })
            .max_by_key(|(p, _, _)| *p)
            .map(|(_, _, kind)| kind)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn r(l: i32, c: i32, e: i32) -> Range {
        Range {
            start_line: l,
            start_column: c,
            end_line: l,
            end_column: e,
        }
    }

    const CS: &str = r#"namespace Demo;
public class Square : IShape // a { in a comment
{
    public double Side { get; }
    public Square(double side) { Side = side; }
    public double Area()
    {
        var s = "}"; /* } */ var c = '}';
        return s.Length * @"a""}";
    }
    public Square Scale(int f) => new Square(f) { };
    public abstract void Draw();
}
"#;

    #[test]
    fn scopes() {
        let code = Code::new(CS);
        // class Square: lines 2-13.
        assert_eq!(
            code.scope(&r(2, 14, 19)),
            Some(Range {
                start_line: 2,
                start_column: 14,
                end_line: 13,
                end_column: 1
            })
        );
        // Property with accessors.
        assert_eq!(
            code.scope(&r(4, 19, 22))
                .map(|s| (s.end_line, s.end_column)),
            Some((4, 31))
        );
        // Method whose body has braces in strings, comments and chars.
        assert_eq!(
            code.scope(&r(6, 19, 22))
                .map(|s| (s.end_line, s.end_column)),
            Some((10, 5))
        );
        // Expression body with an initializer block.
        assert_eq!(
            code.scope(&r(11, 19, 23))
                .map(|s| (s.end_line, s.end_column)),
            Some((11, 52))
        );
        // Declaration without a body.
        assert_eq!(
            code.scope(&r(12, 26, 29))
                .map(|s| (s.end_line, s.end_column)),
            Some((12, 32))
        );
    }

    #[test]
    fn keywords() {
        let code = Code::new(CS);
        assert_eq!(code.type_keyword(&r(2, 14, 19)), Some(SymbolKind::Class));
        let code = Code::new(
            "public interface IShape\n{\n}\ninternal record struct P(int X);\nenum E { A }",
        );
        assert_eq!(
            code.type_keyword(&r(1, 18, 23)),
            Some(SymbolKind::Interface)
        );
        assert_eq!(code.type_keyword(&r(4, 24, 24)), Some(SymbolKind::Struct));
        assert_eq!(code.type_keyword(&r(5, 6, 6)), Some(SymbolKind::Enum));
        assert_eq!(code.type_keyword(&r(3, 1, 1)), None);
    }

    /// The end of the body of the definition named at `token`.
    fn body_end(code: &Code, token: Range) -> Option<(i32, i32)> {
        code.scope(&token).map(|s| (s.end_line, s.end_column))
    }

    /// The 1-based column of the last `c` on a line of `text`.
    fn last(text: &str, line: usize, c: char) -> i32 {
        text.lines().nth(line - 1).unwrap().rfind(c).unwrap() as i32 + 1
    }

    #[test]
    fn interpolated_strings() {
        let text = r#"class A
{
    string M(bool x) => $"{(x ? "}" : "{")} done";
    string N(int v) { return $@"{v} ""q"" {{x}} {new { A = "}" }.A}"; }
    string R() { return $$"""{ "json": {{Value("}")}} }"""; }
    int Value(string s) => s.Length;
}
"#;
        let code = Code::new(text);
        // Quotes and braces in the holes do not end the string.
        assert_eq!(body_end(&code, r(3, 12, 12)), Some((3, last(text, 3, ';'))));
        assert_eq!(body_end(&code, r(4, 12, 12)), Some((4, last(text, 4, '}'))));
        assert_eq!(body_end(&code, r(5, 12, 12)), Some((5, last(text, 5, '}'))));
        assert_eq!(body_end(&code, r(6, 9, 13)), Some((6, last(text, 6, ';'))));
        // The class still ends on its own brace.
        assert_eq!(body_end(&code, r(1, 7, 7)), Some((7, 1)));
    }

    #[test]
    fn conditional_compilation() {
        let text = "class B\n\
                    {\n\
                    #if NET8_0\n\
                    \x20   void M(System.Span<int> s) {\n\
                    #else\n\
                    \x20   void M(int[] s) {\n\
                    #endif\n\
                    \x20       Use(s);\n\
                    \x20   }\n\
                    \x20   void Use(object o) { }\n\
                    }\n";
        // Without the index, the first branch: M ends on line 9, not 11.
        let code = Code::new(text);
        assert_eq!(body_end(&code, r(4, 10, 10)), Some((9, 5)));
        assert_eq!(body_end(&code, r(10, 10, 12)), Some((10, 26)));
        assert_eq!(body_end(&code, r(1, 7, 7)), Some((11, 1)));
        // The index has occurrences on the #else branch: that one is kept.
        let active: HashSet<i32> = [6, 8].into_iter().collect();
        let code = Code::with_active_lines(text, &active);
        assert_eq!(body_end(&code, r(6, 10, 10)), Some((9, 5)));
        assert_eq!(body_end(&code, r(1, 7, 7)), Some((11, 1)));
    }
}
