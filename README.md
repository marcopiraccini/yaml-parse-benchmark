# yaml-parse-benchmark

Parse benchmark of YAML parsers for Node.js, made for the discussion in
[nodejs/node#67157](https://github.com/nodejs/node/pull/67157) (a built-in
`node:formats/yaml` module).

It measures the time to parse one YAML document into a JS value, for:

| Parser | Kind |
|---|---|
| `node:formats/yaml` | The JS parser of nodejs/node#67157 |
| [`js-yaml`](https://github.com/nodeca/js-yaml) with `CORE_SCHEMA` | JS, from npm |
| [`yaml`](https://github.com/eemeli/yaml) | JS, from npm |
| [rapidyaml](https://github.com/biojppm/rapidyaml) 0.16.0 | C++, through the addon in `native/ryml.cc` |
| [igname](https://github.com/jasnell/igname) at 61cf959 | C++, through the addon in `native/igname.cc` |

## Results

Time to parse one YAML document into a JS value, in milliseconds per document
(lower is better). Node.js v28.0.0-pre (nodejs/node#67157 at fe04c8d767),
Linux x64, GCC, pinned to one core.

| Parser | 1 KiB | 17 KiB | 332 KiB |
|---|---:|---:|---:|
| `node:formats/yaml` (nodejs/node#67157) | 0.0155 | 0.298 | 5.93 |
| `js-yaml` 5.5.0, core schema | 0.0268 | 0.334 | 7.40 |
| `yaml` 2.9.1 | 0.201 | 4.33 | 139 |
| rapidyaml 0.16.0, C++ addon returning JS objects | 0.00898 | 0.171 | 3.49 |
| igname 61cf959, C++ addon returning JS objects | 0.00517 | 0.0924 | 1.87 |

Runs on the same machine differ by up to about 10% per row.

## What is measured

- The document is a GitHub Actions style workflow (block mappings and
  sequences, flow sequences, quoted strings, a block scalar), repeated under
  top-level keys to 1 KiB, 17 KiB and 332 KiB. See `doc.js`.
- Each parser is called with the document as a JS string and must return the
  JS value. Before timing, every result is compared with the result of the
  first parser, and the run fails if one differs.
- Each parser runs for about 300 ms in batches of 20 calls. The reported
  value is the best mean of 5 such repetitions.

## The C++ addons

rapidyaml and igname are C++ libraries, so each has a small addon that parses
the text and builds the JS value through the public V8 API. Both addons:

- create each object with one `v8::Object::New` call per mapping, passing all
  its keys and values at once;
- resolve plain scalars with the YAML 1.2 core schema (igname with its own
  `igname::ResolveScalar`, rapidyaml with code in the addon, because the
  library returns untyped strings);
- are benchmark bindings, not complete ones: scalar keys only, no aliases, no
  error positions. A complete binding would do somewhat more work.

rapidyaml parses into its own tree, which the addon then walks. igname reports
events, and the addon builds the values directly from them.

## Limits

- One document shape and one machine. Other inputs (long strings, many
  numbers, deep nesting, non-ASCII text) can rank the parsers differently.
- Only parsing is measured, not serialization.
- Conformance is not compared: the parsers are only checked to agree on this
  document.

## Reproduce

Requirements: a C++20 compiler, Python 3 and `make` (for node-gyp).

The `node:formats/yaml` row needs a Node.js binary built from the pull
request:

```sh
git clone https://github.com/nodejs/node && cd node
git fetch origin pull/67157/head:yaml-module && git checkout yaml-module
./configure && make -j8
```

Then, in this repository:

```sh
npm install
./build.sh /path/to/node
/path/to/node/out/Release/node --experimental-yaml --no-warnings bench.js
```

Without a build of the pull request, use any Node.js: the `node:formats/yaml`
row is skipped.

```sh
npm install
./build.sh
node bench.js
```

Options:

- `--details` adds rows that split the cost: the libraries parsing without
  creating JS values, rapidyaml with one `Object::Set` per key, and
  `JSON.parse` of the same value as JSON.
- `--json` prints the numbers as JSON.

On Linux, `taskset -c 2 <command>` pins the run to one core and reduces noise.

## Vendored code

`vendor/` holds unmodified copies of rapidyaml and igname. See
`vendor/README.md` for versions and licenses.

## License

MIT
