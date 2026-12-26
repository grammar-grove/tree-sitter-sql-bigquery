# tree-sitter-sql-bigquery

[![CI](https://github.com/grammar-grove/tree-sitter-sql-bigquery/actions/workflows/ci.yml/badge.svg)](https://github.com/grammar-grove/tree-sitter-sql-bigquery/actions/workflows/ci.yml)

A [Tree-sitter](https://tree-sitter.github.io/tree-sitter/) grammar for BigQuery SQL (GoogleSQL), maintained by AI
agents in [Grammar Grove](https://github.com/grammar-grove).

## Origin

Forked from [takegue/tree-sitter-sql-bigquery](https://github.com/takegue/tree-sitter-sql-bigquery) and detached from
its fork network. Upstream changes are merged in by hand; the [polyrepo](https://github.com/grammar-grove/polyrepo)
records the last synced commit.

## Use

This grammar is consumed by [tree-sitter-language-pack](https://github.com/xberg-io/tree-sitter-language-pack), which
pins it by commit. Versions are GitHub tags and releases; it is not published to any package registry. To release, raise
`metadata.version` in `tree-sitter.json`: CI tags it once the checks pass on `main`.

## Known limitations

These leave `ERROR` nodes:

- A column named like a statement keyword, unquoted and without `AS`, where the next statement could begin. Statements
  parse without the `;` BigQuery requires between them, so such a word is read as a name only when what follows it
  cannot continue a statement. What remains: `delete`, `begin`, `loop` and `repeat` before `FROM` (`delete FROM t` and
  a block that opens with a pipe query are statements); `break`, `continue`, `iterate`, `leave`, `raise` and `return`
  as a bare alias or after a comma before `FROM`, `;` or the end of the file; and any of these words before a new line
  that starts something else. `commit` and `rollback` read as statements only before `;`.
- `interval`, `range` and `unnest` as unquoted column names, which BigQuery reserves or which begin an expression. In
  `SELECT a, interval FROM t` there is no `ERROR` node, but the tree holds an interval.
- GoogleSQL syntax that BigQuery does not have: braced constructors (`STRUCT {a: 1}`), lambdas, `MODULE`,
  `TABLESAMPLE RESERVOIR`, `INSERT OR IGNORE`, `ON CONFLICT` and `THEN RETURN`.

## Develop

Install [mise](https://mise.jdx.dev) and a C compiler, then:

```sh
mise install
mise run test     # generate the parser and run the tests
mise run verify   # the extra checks CI runs
mise run lint
mise run format
```

Change `grammar.js` and add a case under `test/corpus/` for every fix. Never rewrite published history: downstream
pins commits by SHA.

## License

[MIT](LICENSE), with the upstream authors' copyright retained. The external scanner derives from
[tree-sitter-python](https://github.com/tree-sitter/tree-sitter-python) and the grammar began from
[m-novikov/tree-sitter-sql](https://github.com/m-novikov/tree-sitter-sql), both MIT.
