'use strict'

// The benchmark document: a GitHub Actions style workflow, repeated under
// top-level keys to reach the target size.
const unit = `name: CI
on:
  push:
    branches: [main, "release-*"]
  pull_request:
    types: [opened, synchronize]
env:
  NODE_VERSION: 24
  FORCE_COLOR: "1"
jobs:
  test:
    runs-on: \${{ matrix.os }}
    timeout-minutes: 30
    strategy:
      fail-fast: false
      matrix:
        os: [ubuntu-latest, macos-latest, windows-latest]
        node: [20, 22, 24]
    steps:
      - uses: actions/checkout@v4
        with:
          fetch-depth: 0
          persist-credentials: false
      - name: Setup node
        uses: actions/setup-node@v4
        with:
          node-version: \${{ matrix.node }}
      - run: npm ci
      - run: npm test -- --reporter=tap
      - name: Upload
        if: failure()
        run: |
          echo "tests failed on \${{ matrix.os }}"
          exit 1
`

const indented = unit.split('\n').map((line) => (line ? '  ' + line : line)).join('\n')

function buildDoc (copies) {
  let out = ''
  for (let i = 0; i < copies; i++) {
    out += `wf${i}:\n` + indented
  }
  return out
}

module.exports = { buildDoc }
