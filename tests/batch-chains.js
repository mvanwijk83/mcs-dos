// Keep direct chaining cases separate so the fixture stays below its RAM arena.
process.argv.push('--chains');
require('./batch-language');
