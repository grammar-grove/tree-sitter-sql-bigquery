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

- Unquoted project names with dashes (`FROM my-project.dataset.table`); quoted names parse.
- A column named `json` used as a bare argument (`TRIM(json)`).
- Column name lists of views (`CREATE VIEW v (a, b) AS ...`).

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
