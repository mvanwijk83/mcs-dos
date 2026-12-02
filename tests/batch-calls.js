// Share the interpreter fixture; run CALL-specific cases in a separate image.
process.argv.push('--calls');
require('./batch-language');
