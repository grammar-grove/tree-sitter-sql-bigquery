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

- A column named like a statement keyword (`delete`, `update`, `begin` and so on) as a bare alias or after a comma in a
  select list. Statements parse without the `;` BigQuery requires between them, so such a word there reads as the next
  statement. With `AS`, or as the first item, it parses. `commit` and `rollback` read as statements only before `;`.
- `interval`, `range` and `unnest` as unquoted column names, which BigQuery reserves or which begin an expression.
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
