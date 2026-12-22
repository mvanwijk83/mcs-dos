// Real cartridge CALLs, frozen parser state, source identity and whole-job cleanup.
const assert=require('assert/strict'),fs=require('fs');
const {execFileSync}=require('child_process'),{tool}=require('./setup');
require('./shell')('batch-call',async({disk,command,enter,keys,until,memory})=>{
 const layout=JSON.parse(fs.readFileSync('build/easyflash/layout.json'));
 const map=fs.readFileSync('build/easyflash/shell.map','utf8');
 const address=name=>parseInt(map.match(new RegExp('^([0-9a-f]+) - [0-9a-f]+ : '+name+',','m'))[1],16);
 async function word(p){const a=await memory(p,p+1);return a[0]|a[1]<<8;}
 async function allocations(){
  const result=[];let p=await word(address('memory_blocks'));
  while(p){assert(result.length<300,'cyclic allocation list');const b=await memory(p,p+24),size=b[2]|b[3]<<8;
   result.push({record:p,start:p+25-size,size,bytes:b[4]|b[5]<<8,name:Buffer.from(b.slice(6,23)).toString('latin1').split('\0')[0],kind:b[23]});p=b[0]|b[1]<<8;}
  return result;
 }
 const fixtures={
  'parent.bat':'@echo off\rcall child "two words" /C\rif not errorlevel 23 echo BAD-STATUS\recho PARENT=%1,%9\rcall child AGAIN\rsubst 9: 8:\\\rcall 9:child.bat ALIAS\rsubst 9: /d\rpause PARENT-PAUSED\recho PARENT-DONE\r',
  'child.bat':'@echo off\recho CHILD=%1,%2,%9\rmem /c >0:CALLMEM.TXT\rpause CHILD-PAUSED-%1\rexit /b 23\r',
  'change.bat':'@echo off\rset V=AFTER\r',
  'loop.bat':'@echo off\rfor %%a in (X Y) do echo CHILD-LOOP=%%a\recho CHILD-ARG=%1\rexit /b 17\r',
  'blocks.bat':'@echo off\rset V=BEFORE\rif x==x (\rcall change.bat\recho FROZEN=%V%\r)\recho LIVE=%V%\rfor %%a in (A B) do (\rcall loop.bat %%a\recho PARENT-LOOP=%%a\r)\recho PARENT-ARG=%1\rcall "two words.bat" "quoted arg"\recho BLOCK-DONE\r',
  'two words.bat':'@echo off\recho QUOTED=%1\r',
  'missing.bat':'@echo off\rcall absent.bat\rif errorlevel 1 echo MISSING-CAUGHT\rcall program.exe\rif errorlevel 1 echo TYPE-CAUGHT\rcall\rif errorlevel 1 echo ARG-CAUGHT\recho FAILURE-DONE\r',
  'self.bat':'@echo off\rcall self.bat\rexit\r',
  'syntax.bat':'@echo off\rif x==x (\r',
  'fatal.bat':'@echo off\rcall syntax.bat\recho WRONG\r',
  'job.bat':'@echo off\rfor %%a in (A B) do (call jobchild.bat %1\rif not errorlevel 31 echo WRONG\recho JOB-RETURNED\rexit /b 32)\recho WRONG\r',
  'jobchild.bat':'@echo off\rif %1==LOCAL exit /b 31\rcall jobdeep.bat %1\recho WRONG\r',
  // An extensionless "missing" now runs the missing.bat fixture above.
  'jobdeep.bat':'@echo off\rfor %%b in (1 2) do (if %1==GLOBAL exit 47\rnosuchcmd\rexit)\recho WRONG\r',
  'chain.bat':'@echo off\rfor %%a in (A B) do (call chainchild.bat %%a %2\rif not errorlevel 37 echo WRONG\recho CHAIN-PARENT=%%a,%1)\rexit /b 53\r',
  'chainchild.bat':'@echo off\rfor %%f in (1 2) do (chainend.bat %1 %2\recho WRONG)\recho WRONG\r',
  'chainend.bat':'@echo off\rfor %%a in (X Y) do echo CHAIN-END=%%a,%1\rif %2==GLOBAL exit 37\rexit /b 37\r',
  'version.bat':'@echo off\recho VERSION-OLD\r',
  'replacement.bat':'@echo off\recho VERSION-NEW\r',
  'drive.bat':'@echo off\r0:\r',
  'g1a.bat':'@echo off\recho ORDINARY-NATIVE\r',
  'g1x.bat':'@echo off\recho GRAPHIC-NATIVE\r',
  'native.bat':'@echo off\rfor %%f in (g1*.bat) do call %%f\recho NATIVE-DONE\r',
  'cwd.bat':'@echo off\rcall 8:drive.bat\recho CHILD-DRIVE=%DRIVE%\r8:\recho DRIVE-DONE\r',
  'replace.bat':'@echo off\rcall version.bat\rcopy replacement.bat version.bat /p\rcall version.bat\recho CACHE-EDIT-DONE\r'
 };
 await command('detach 8');const args=['-attach',disk];let i=0;
 for(const [name,text]of Object.entries(fixtures)){const file='build/call-session-'+i++;fs.writeFileSync(file,require('../scripts/petscii')(text));args.push('-write',file,name+',s');}
 execFileSync(tool('vice','c1541'),args,{stdio:'pipe',windowsHide:true});
 // A graphic PETSCII A and an ordinary A are distinct native filenames.
 const image=fs.readFileSync(disk);
 function sector(t,s){let n=0;for(let i=1;i<t;++i)n+=i<=17?21:i<=24?19:i<=30?18:17;return(n+s)*256;}
 let track=18,sec=1,renamed=false;
 while(track){const base=sector(track,sec);for(let n=0;n<8;++n){const p=base+n*32+5;if(image.subarray(p,p+7).equals(Buffer.from('G1X.BAT'))){image[p+2]=0xc1;renamed=true;}}track=image[base];sec=image[base+1];}
 assert(renamed);fs.writeFileSync(disk,image);
 await command(`attach "${disk}" 8`);
 await enter('nlsfunc US');await enter('cls');
 let text=await enter('call /?');assert(text.includes('Calls one batch program from another.')&&text.includes('CALL [drive:][path]filename [arguments]'),text);
 // Outside a batch, CALL is a no-op, as with the other batch-only controls.
 text=await enter('call child.bat');assert(!text.includes('CHILD-PAUSED'),text);assert.deepEqual(await allocations(),[]);
 await keys('parent.bat ORIGINAL\\x0d');text=await until(s=>s.includes('CHILD-PAUSED'));
 assert(text.toUpperCase().includes('CHILD="TWO WORDS",/C,'),text);
 let a=await allocations();assert.equal(a.filter(b=>b.kind===1).length,2);assert.equal(a.filter(b=>b.kind===4).length,1);
 const child=a.find(b=>b.name.toUpperCase()==='CHILD.BAT');assert(child);const saved=a.find(b=>b.kind===4);
 assert(saved.size<100,JSON.stringify(a));console.log('Measured simple CALL continuation:',saved.size,'bytes');
 const first=child.record;
 for(const expected of ['AGAIN','ALIAS']){
  await keys('\\x20');text=await until(s=>s.includes('CHILD-PAUSED-'+expected));
  if(expected==='AGAIN')assert(text.includes('PARENT=ORIGINAL,')&&!text.includes('BAD-STATUS'),text);
   a=await allocations();assert.equal(a.filter(b=>b.kind===1).length,2);assert(a.find(b=>b.name.toUpperCase()==='CHILD.BAT'),'repeated/aliased disk source must execute');
 }
 console.log('PASS repeated and SUBST-aliased CALL execution');
 await keys('\\x20');await until(s=>s.includes('PARENT-PAUSED'));
 a=await allocations();assert.equal(a.filter(b=>b.kind===4).length,0);assert.equal(a.filter(b=>b.kind===1).length,2);
 await keys('\\x20');await until(s=>s.endsWith('8:\\>'));assert.deepEqual(await allocations(),[]);
 text=await enter('type 0:callmem.txt /h:8');assert(/Call state +[0-9A-F]{4}-[0-9A-F]{4} +[0-9,]+[ \t]*(?:\r?\n|$)/.test(text)&&/CHILD\.BAT +[0-9A-F]{4}-[0-9A-F]{4} +[0-9,]+ RUN/.test(text)&&/PARENT\.BAT +[0-9A-F]{4}-[0-9A-F]{4} +[0-9,]+ W/.test(text)&&!text.includes('CALL STATE'),text);
 await enter('cls');text=await enter('blocks.bat ORIGINAL');
 for(const expected of ['FROZEN=BEFORE','LIVE=AFTER','CHILD-LOOP=X','CHILD-LOOP=Y','CHILD-ARG=A','CHILD-ARG=B','PARENT-LOOP=A','PARENT-LOOP=B','PARENT-ARG=ORIGINAL','QUOTED="quoted arg"','BLOCK-DONE'])assert(text.toUpperCase().includes(expected.toUpperCase()),expected+'\n'+text);
 assert.deepEqual(await allocations(),[]);
 console.log('PASS frozen blocks, nested FOR state, arguments and quoted filenames');
 await enter('cls');text=await enter('cwd.bat');assert(text.includes('CHILD-DRIVE=0')&&text.includes('DRIVE-DONE'),text);assert.deepEqual(await allocations(),[]);
 await enter('cls');text=await enter('missing.bat');for(const expected of ['MISSING-CAUGHT','TYPE-CAUGHT','ARG-CAUGHT','FAILURE-DONE'])assert(text.includes(expected),text);
 assert.deepEqual(await allocations(),[]);
 await enter('cls');text=await enter('replace.bat');assert(text.includes('VERSION-OLD')&&text.includes('VERSION-NEW')&&text.includes('CACHE-EDIT-DONE'),text);assert.deepEqual(await allocations(),[]);
 await enter('cls');text=await enter('native.bat');assert(text.includes('ORDINARY-NATIVE')&&text.includes('GRAPHIC-NATIVE')&&text.includes('NATIVE-DONE'),text);assert.deepEqual(await allocations(),[]);
 await enter('cls');text=await enter('self.bat');assert(text.includes('Out of memory'),text);assert.deepEqual(await allocations(),[]);
 console.log('PASS directory state, error handling, cache invalidation, native filename identity and OOM');
 await enter('cls');text=await enter('job.bat LOCAL');assert(text.includes('JOB-RETURNED')&&!text.includes('WRONG'),text);assert.deepEqual(await allocations(),[]);
 assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=32'));
 for(const [arg,status]of [['GLOBAL',47],['KEEP',1]]){
  await enter('cls');text=await enter('job.bat '+arg);assert(!text.includes('JOB-RETURNED')&&!text.includes('WRONG')&&!text.includes('Syntax error'),text);
  assert.deepEqual(await allocations(),[]);assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS='+status));
 }
 await enter('exit /b 19');assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=0'));
 console.log('PASS EXIT /B returns locally, EXIT terminates nested jobs, statuses and complete arena cleanup');
 await enter('cls');text=await enter('chain.bat ORIGINAL LOCAL');
 for(const expected of ['CHAIN-END=X,A','CHAIN-END=Y,B','CHAIN-PARENT=A,ORIGINAL','CHAIN-PARENT=B,ORIGINAL'])assert(text.includes(expected),expected+'\n'+text);
 assert(!text.includes('WRONG'),text);assert.deepEqual(await allocations(),[]);assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=53'));
 await enter('cls');text=await enter('chain.bat ORIGINAL GLOBAL');
 assert(text.includes('CHAIN-END=X,A')&&!text.includes('CHAIN-PARENT')&&!text.includes('WRONG'),text);
 assert.deepEqual(await allocations(),[]);assert((await enter('echo STATUS=%ERRORLEVEL%')).includes('STATUS=37'));
 console.log('PASS direct chaining inside CALL and FOR, ancestor return, whole-job exit and allocation cleanup');
 await enter('cls');text=await enter('fatal.bat');assert(text.includes('Syntax error')&&!text.includes('WRONG'),text);assert.deepEqual(await allocations(),[]);
 await enter('cls');await keys('parent.bat STOP\\x0d');await until(s=>s.includes('CHILD-PAUSED'));
 await keys('\\x03');await until(s=>s.includes('Terminate batch job'));await keys('n');await until(s=>s.includes('CHILD-PAUSED-AGAIN'));
 assert.equal((await allocations()).filter(b=>b.kind===4).length,1);
 await keys('\\x03');await until(s=>s.includes('Terminate batch job'));await keys('y');await until(s=>s.endsWith('8:\\>'));
 assert.deepEqual(await allocations(),[]);
 text=await enter('mem');assert(text.includes(require('./mem-report')(layout)),text);
 console.log('PASS CALL help, arguments, EOF/EXIT return, frozen blocks, parent/child FOR, source reuse/aliases, errors/OOM and STOP cleanup');
}).catch(error=>{console.error(error);process.exitCode=1;});
