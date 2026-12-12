// Real native executable in VICE. No game-specific test build or cheats.
const fs = require('fs'), assert = require('assert/strict');
const {root} = require('./setup');
const hex = n => n.toString(16);
const ntsc = process.argv.includes('--ntsc');
async function play({command,keys,until,memory,enter},extended) {
    const map = fs.readFileSync('build/nibbles64/nibbles.map','utf8');
    const address = name => parseInt(map.match(new RegExp('^([0-9a-f]+) - [0-9a-f]+ : '+name+',','m'))[1],16);
    const read = async name => (await memory(address(name)))[0];
    const poke = (name,...data) => command('> '+hex(address(name))+' '+data.map(hex).join(' '));
    const snapshot = name => command('screenshot "'+root.replaceAll('\\','/')+'/build/nibbles64/'+name+'.png" 2');
    const registers = async () => {
        const vic = await memory(0xd000,0xd02c);
        // The DOS prompt animates sprite zero. Only compare stable registers.
        return [vic[0x16],...vic.slice(0x20,0x24),...await memory(0xeb80,0xec3f)];
    };
    const checkArena = async () => {
        const base = address('board');
        const board = await memory(base,base+999);
        const start = 40 * await read('y') + await read('x');
        assert.equal(board[start],0);
        const reached = new Set([start]);
        for (const p of reached) {
            assert(p>=80 && p<960 && p%40!==0 && p%40!==39,'open border');
            for (const d of [-40,40,-1,1]) if (!board[p+d]) reached.add(p+d);
        }
        assert(board.every((v,p)=>v===1 || (v===0 && (p<40 || reached.has(p)))),'unreachable cell');
        return Buffer.from(board).toString('base64');
    };
    const before = await registers();
    await keys('nibbles.com\\x0d');
    await until(t => t.includes('Press any key'));
    const title = await until(t => t.includes('N i b b l e s') && t.includes('*'));
    assert(title.includes('Joystick in port 2'),title);
    await snapshot('title');
    await keys('\\x20');
    await until(t => t.includes('Skill level'));
    await keys('80\\x0dnc');
    await until(t => t.includes('Level 1,  Push Space'));
    await snapshot('ready');
    await keys('\\x20wp');
    await until(t => t.includes('Game Paused'));
    await snapshot('pause');
    console.log('PASS title, settings and pause');
    if (extended) {
        const stop = async pc => {
            const result = await command('break exec '+hex(pc));
            const id = result.match(/(?:BREAK|WATCH):\s*(\d+)/i);
            assert(id,result);
            return id[1];
        };
        const step = await stop(address('step'));
        const resume = async s => {
            if (s) await command('keybuf '+s);
            await command('x');
            await new Promise(resolve => setTimeout(resolve,300));
        };
        await resume('\\x20');
        assert.equal(await read('direction'),0,'W turns north');
        await resume('s');
        assert.equal(await read('direction'),0,'cannot reverse');
        await resume('a');
        assert.equal(await read('direction'),2,'A turns west');
        await resume('s');
        assert.equal(await read('direction'),1,'S turns south');
        await resume('d');
        assert.equal(await read('direction'),3,'D turns east');
        await snapshot('play');
        const startTick = (await memory(0xa2))[0];
        console.log('PASS WASD and reversal guard');
        // Put each digit on the next square. The actual collision, scoring,
        // growth and level-change code still executes for every pickup.
        async function feed() {
            const dir = await read('direction');
            const x = await read('x') + [0,0,-1,1][dir];
            const y = await read('y') + [-1,1,0,0][dir];
            const cell = y*40+x;
            await poke('target',cell&255,cell>>8);
            await resume();
        }
        for (let n=1;n<9;n++) {
            assert.equal(await read('digit'),n);
            await feed();
        }
        assert.equal(await read('score'),36);
        assert.equal(await read('length'),10);
        assert.equal(await read('growing'),64);
        const elapsed = ((await memory(0xa2))[0]-startTick)&255;
        assert.equal(elapsed,36,'eight moves at skill 80');
        console.log('PASS 8 moves in 36 jiffies at skill 80');
        await feed();
        await until(t=>t.includes('Level 2,  Push Space'));
        assert.equal(await read('score'),45);
        console.log('PASS digits 1–9, growth and level advancement');
        const layouts = new Set();
        for(let level=2;level<=10;level++) {
            await resume('\\x20');
            assert.equal(await read('level'),level);
            layouts.add(await checkArena());
            await snapshot('level'+level);
            if (level===10) break;
            await poke('digit',9);
            await feed();
            await until(t=>t.includes('Level '+(level+1)+',  Push Space'));
        }
        assert.equal(layouts.size,9);
        console.log('PASS all nine obstacle layouts');
        await command('delete '+step);
        await until(t=>t.includes('Sammy Dies!'));
        assert.equal(await read('lives'),4);
        for(let i=3;i>=0;i--) {
            await keys('\\x20');
            await until(t=>t.includes('Sammy Dies!') && t.includes('Lives: '+i));
        }
        await keys('\\x20');
        await until(t=>t.includes('Play Again?'));
        await snapshot('gameover');
        await keys('y');
        await until(t=>t.includes('Level 1,  Push Space'));
        assert.equal(await read('lives'),5);
        assert.equal(await read('score'),0);
        console.log('PASS lives, game over and replay');
        // Drive the active-low CIA1 port A pins at the instant the actual
        // game samples port 2. KERNAL keyboard scanning resets the latch.
        const asm = fs.readFileSync('build/nibbles64/nibbles.asm','utf8');
        const sample = parseInt(asm.match(/^([0-9a-f]+) : ad 00 dc LDA/m)[1],16);
        const stick = await stop(sample);
        await resume();
        await command('> dc00 6f'); // fire
        await resume();
        assert.equal(await read('lastJoy'),16);
        const sid = await command('io d400');
        // Check the five bytes written to voice 1. VICE's decoded FREQ
        // line can disagree with the raw high byte when using dummy audio.
        assert.match(sid,ntsc ? /d400\s+62 08 00 08\s+41/i : /d400\s+b4 08 00 08\s+41/i);
        console.log('PASS SID round-start pitch, 50% pulse and gate');
        await command('> dc00 7e'); // up
        await command('delete '+stick);
        const move = await stop(address('step'));
        await resume();
        assert.equal(await read('direction'),0,'joystick up');
        await command('delete '+move);
        console.log('PASS port 2 fire and steering');
    }
    await keys('q');
    await until(t=>t.endsWith('8:\\>'));
    assert.deepEqual(await registers(),before);
    const status = await enter('echo GAME=%ERRORLEVEL%');
    assert(status.includes('GAME=0'),status);
    if (extended) {
        await keys('nibbles.com\\x0d');
        await until(t => t.includes('Press any key'));
        await keys('\\x20');
        await until(t => t.includes('Skill level'));
        await keys('100\\x0dym');
        await until(t => t.includes('Level 1,  Push Space'));
        assert.equal(await read('skill'),100);
        assert.equal(await read('faster'),1);
        assert.equal((await memory(0xd021))[0]&15,0);
        assert.equal((await memory(0xd800+40))[0]&15,12);
        assert.equal((await memory(0xd016))[0]&16,0);
        await checkArena();
        await snapshot('mono');
        await keys('q');
        await until(t=>t.endsWith('8:\\>'));
        assert.deepEqual(await registers(),before);
        console.log('PASS second launch, expert speed, acceleration and monochrome palette');
    }
    console.log('PASS NIBBLES.COM return, charset, screen mode and colors');
}
module.exports = play;
if (require.main === module) {
    const disk = require('../sdk/examples');
    require('./shell')('nibbles',async session=>{
        await session.command('detach 8');
        await session.command(`attach "${disk}" 8`);
        await play(session,true);
    },undefined,{viceArgs:ntsc?['-ntsc']:[]}).catch(e=>{console.error(e);process.exitCode=1});
}
