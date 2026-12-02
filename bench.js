'use strict'

// Time to parse one YAML document into a JS value, in milliseconds per
// document, for several parsers. Rows whose parser is not available are
// skipped (see README.md).
//
//   node --experimental-yaml --no-warnings bench.js [--details] [--json]

const { buildDoc } = require('./doc.js')

function tryRequire (id) {
  try {
    return require(id)
  } catch {
    return null
  }
}

function version (id) {
  try {
    return require(`${id}/package.json`).version
  } catch {
    return 'unknown version'
  }
}

const details = process.argv.includes('--details')
const asJson = process.argv.includes('--json')

const nodeYaml = tryRequire('node:formats/yaml')
const jsYaml = tryRequire('js-yaml')
const yamlPkg = tryRequire('yaml')
const ryml = tryRequire('./native/build/Release/ryml.node')
const igname = tryRequire('./native/build/Release/igname.node')

// `fn` runs for about `budget` ms in batches of 20 calls. The reported value
// is the best mean over 5 repetitions.
function msPerCall (fn, budget = 300) {
  let best = Infinity
  for (let rep = 0; rep < 5; rep++) {
    let calls = 0
    const start = process.hrtime.bigint()
    let elapsed = 0n
    while (elapsed < BigInt(budget) * 1000000n) {
      for (let i = 0; i < 20; i++) fn()
      calls += 20
      elapsed = process.hrtime.bigint() - start
    }
    best = Math.min(best, Number(elapsed) / 1e6 / calls)
  }
  return best
}

// [name, parse function, whether the result is a value to compare]
const parsers = []
if (nodeYaml) {
  parsers.push(['`node:formats/yaml` (nodejs/node#67157)', (text) => nodeYaml.parse(text), true])
}
if (jsYaml) {
  const options = { schema: jsYaml.CORE_SCHEMA }
  parsers.push([`\`js-yaml\` ${version('js-yaml')}, core schema`, (text) => jsYaml.load(text, options), true])
}
if (yamlPkg) {
  parsers.push([`\`yaml\` ${version('yaml')}`, (text) => yamlPkg.parse(text), true])
}
if (ryml) {
  parsers.push(['rapidyaml 0.16.0, C++ addon returning JS objects', (text) => ryml.parseBatch(text), true])
}
if (igname) {
  parsers.push(['igname 61cf959, C++ addon returning JS objects', (text) => igname.parse(text), true])
}
if (details) {
  if (ryml) {
    parsers.push(['rapidyaml, addon with `Object::Set` per key', (text) => ryml.parseSet(text), true])
    parsers.push(['rapidyaml, parse only (no JS values)', (text) => ryml.parseOnly(text), false])
  }
  if (igname) {
    parsers.push(['igname, parse only (no JS values)', (text) => igname.parseOnly(text), false])
  }
}

if (parsers.length === 0) {
  console.error('No parser available. Run `npm install` and `./build.sh` first.')
  process.exit(1)
}

const kJsonRow = '`JSON.parse` of the same value as JSON'
const sizes = [1, 20, 400]
const columns = []
const rows = new Map()
for (const [name] of parsers) rows.set(name, [])
if (details) rows.set(kJsonRow, [])

for (const copies of sizes) {
  const text = buildDoc(copies)
  columns.push(`${(text.length / 1024).toFixed(0)} KiB`)

  // Every parser that returns a value must return the same one.
  const expected = JSON.stringify(parsers[0][1](text))
  for (const [name, parse, check] of parsers) {
    if (check && JSON.stringify(parse(text)) !== expected) {
      throw new Error(`${name}: result differs from ${parsers[0][0]}`)
    }
    rows.get(name).push(msPerCall(() => parse(text)))
  }
  if (details) {
    rows.get(kJsonRow).push(msPerCall(() => JSON.parse(expected)))
  }
}

if (asJson) {
  const out = {
    node: process.version,
    platform: process.platform,
    arch: process.arch,
    unit: 'ms per document',
    columns,
    rows: Object.fromEntries(rows)
  }
  console.log(JSON.stringify(out, null, 2))
} else {
  console.log('Time to parse one YAML document into a JS value, in milliseconds per document (lower is better).')
  console.log(`Node.js ${process.version}, ${process.platform} ${process.arch}.\n`)
  console.log(`| Parser | ${columns.join(' | ')} |`)
  console.log(`|---|${columns.map(() => '---:').join('|')}|`)
  for (const [name, values] of rows) {
    const cells = []
    for (const ms of values) cells.push(ms.toPrecision(3))
    console.log(`| ${name} | ${cells.join(' | ')} |`)
  }
}
