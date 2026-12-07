// Human-readable budgets from the same linked artifacts used by the builder.
module.exports = function report(map, layout) {
    const hex = n => '$'+n.toString(16).toUpperCase().padStart(4,'0');
    const rows = [...map.matchAll(/^([\da-f]{4}) - ([\da-f]{4}) : (\S+), DATA:bss$/gm)]
        .map(m=>({name:m[3],start:parseInt(m[1],16),bytes:parseInt(m[2],16)-parseInt(m[1],16)}))
        .sort((a,b)=>b.bytes-a.bytes).slice(0,20);
    return `# Build ${layout.buildNumber}\n\n`+
        `Resident headroom: **${layout.workspace.start-layout.bssEnd} bytes** below ${hex(layout.workspace.start)}.\n\n`+
        `Dynamic C stack: ${hex(layout.stack.start)}–${hex(layout.stack.end-1)} (${layout.stack.end-layout.stack.start} bytes); remaining stack-region space holds static frames.\n\n`+
        `Filesystem bridge saves ${layout.driverZp.bytes} zero-page bytes. Runtime stack margins are measured by maintenance-session.\n\n`+
        `Private flash cache: ${hex(layout.flashCache.start)}–${hex(layout.flashCache.end-1)} (${layout.flashCache.end-layout.flashCache.start} bytes). EasyAPI retains $0400–$06FF for live routines.\n\n`+
        '## ROM banks\n\n| Bank | Module | Used | Free |\n|---:|---|---:|---:|\n'+
        layout.commandBanks.map(b=>`| ${b.bank} | ${b.name} | ${b.used} | ${b.free} |`).join('\n')+
        '\n\n## Largest resident BSS objects\n\n| Object | Address | Bytes |\n|---|---|---:|\n'+
        rows.map(o=>`| ${o.name} | ${hex(o.start)} | ${o.bytes} |`).join('\n')+'\n';
};
