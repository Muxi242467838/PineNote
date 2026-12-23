'use strict'
// PineNote账号服务。默认通过独立进程的输入输出通信，网络模式仅监听回环地址。
const {DatabaseSync}=require('node:sqlite')
const {randomBytes,scryptSync,timingSafeEqual}=require('node:crypto')
const fs=require('node:fs'), path=require('node:path')
const dir=process.env.PINE_DATA||path.join(process.env.LOCALAPPDATA||require('node:os').homedir(),'PineNote','accounts')
fs.mkdirSync(dir,{recursive:true})
const db=new DatabaseSync(path.join(dir,'pine.db'))
db.exec(`PRAGMA busy_timeout=5000;
PRAGMA foreign_keys=ON;
CREATE TABLE IF NOT EXISTS users(
 id INTEGER PRIMARY KEY, login TEXT UNIQUE NOT NULL, nick TEXT NOT NULL, bio TEXT DEFAULT '',
 salt BLOB NOT NULL, hash BLOB NOT NULL);
CREATE TABLE IF NOT EXISTS links(
 sender INTEGER REFERENCES users(id), target INTEGER REFERENCES users(id),
 accepted INTEGER NOT NULL DEFAULT 0, CHECK(sender<>target));
CREATE UNIQUE INDEX IF NOT EXISTS pair ON links(min(sender,target),max(sender,target));`)
db.exec("CREATE TABLE IF NOT EXISTS presence(sid TEXT PRIMARY KEY,uid INTEGER,seen INTEGER)")

db.exec("CREATE TABLE IF NOT EXISTS tickets(sid TEXT PRIMARY KEY,id INTEGER,expires INTEGER); CREATE TABLE IF NOT EXISTS chat(seq INTEGER PRIMARY KEY,sender INTEGER,target INTEGER,body TEXT,stamp INTEGER); CREATE INDEX IF NOT EXISTS conversation ON chat(sender,target,seq)")
db.exec("CREATE TABLE IF NOT EXISTS seenchat(reader INTEGER,peer INTEGER,lastseq INTEGER,PRIMARY KEY(reader,peer))")
function digest(value){return require('node:crypto').createHash('sha256').update(value).digest('hex')}

function pulse(v,now){
 run("INSERT OR REPLACE INTO presence VALUES(?,?,?)",v.sid,v.id,now)
 run("DELETE FROM presence WHERE seen<?",now-90000)
}
const get=(sql,...p)=>db.prepare(sql).get(...p)
const run=(sql,...p)=>db.prepare(sql).run(...p)
const publicFields='id+100000 AS id,nick,bio'
function check(ok,message){if(!ok)throw new Error(message,{cause:'input'})}
function clean(s,max,empty=false){
 check(typeof s==='string'&&s.length<=max&&(empty||s.trim())&&!/[\x00-\x1f]/.test(s),'请检查输入长度和内容')
 return s.trim()
}
function key(password,salt){
 return scryptSync(password,salt,32,{N:131072,r:8,p:1,maxmem:160*1024*1024})
}
function execute(q){
 const now=Date.now()

 const op=q.op
 if(op==='register'||op==='login'){
  const login=clean(q.login,32).toLowerCase()
  check(/^[a-z][a-z0-9_]{2,31}$/.test(login),'账号以字母开头，限 3–32 位英文字母、数字或下划线')
  check(typeof q.password==='string'&&q.password.length>=8&&q.password.length<=128,'密码需为 8–128 位')
  let u=get('SELECT * FROM users WHERE login=?',login)
  if(op==='register'){
   check(!u,'该账号已注册')
   const nick=clean(q.nick,20),salt=randomBytes(16)
   const result=run('INSERT OR IGNORE INTO users(login,nick,salt,hash) VALUES(?,?,?,?)',login,nick,salt,key(q.password,salt))
   check(result.changes,'该账号已注册')
   u={id:result.lastInsertRowid}
  }else{
   const hash=key(q.password,u?.salt||randomBytes(16))
   check(u&&timingSafeEqual(hash,u.hash),'账号或密码错误')
  }
  const token=randomBytes(32).toString('hex')
  const sid=digest(token)
  run("DELETE FROM tickets WHERE expires<?",now)
  run("INSERT INTO tickets VALUES(?,?,?)",sid,u.id,now+30*86400000)
  if(q.visible!==false)pulse({id:u.id,sid},now)
  return {token,me:get('SELECT '+publicFields+',login FROM users WHERE id=?',u.id)}
 }
 const sid=digest(q.token||'')
 const me=get("SELECT id FROM tickets WHERE sid=? AND expires>?",sid,now)?.id
 if(!me)return {expired:true,error:'请重新登录'}
 if(op==='logout'){run("DELETE FROM presence WHERE sid=?",sid);run("DELETE FROM tickets WHERE sid=?",sid);return {}}
 if(q.visible===false)run('DELETE FROM presence WHERE sid=?',sid);else pulse({sid,id:me},now)
 if(op==='profile'||op==='update'){
  if(op==='update')run('UPDATE users SET nick=?,bio=? WHERE id=?',clean(q.nick,20),clean(q.bio,100,true),me)
  return {me:get('SELECT '+publicFields+',login FROM users WHERE id=?',me)}
 }
 if(op==='search'||op==='list'){
  const search=op==='search'
  const term=search?clean(q.term,32):''
  const sql=`SELECT u.id+100000 AS id,u.nick,u.bio, CASE WHEN l.accepted=1 AND EXISTS(SELECT 1 FROM presence WHERE uid=u.id AND seen>unixepoch()*1000-90000) THEN 1 ELSE 0 END AS online,
    CASE WHEN l.accepted=1 THEN (SELECT count(*) FROM chat WHERE sender=u.id AND target=? AND seq>coalesce((SELECT lastseq FROM seenchat WHERE reader=? AND peer=u.id),0)) ELSE 0 END AS unread,
    CASE WHEN l.accepted=1 THEN 'friend' WHEN l.sender=u.id THEN 'in'
    WHEN l.target=u.id THEN 'out' ELSE 'none' END AS state
    FROM users u LEFT JOIN links l ON (l.sender=? AND l.target=u.id) OR (l.target=? AND l.sender=u.id)
    WHERE u.id<>? AND `+(search?'(instr(lower(u.nick),lower(?))>0 OR CAST(u.id+100000 AS TEXT)=?)':'l.sender IS NOT NULL')+' ORDER BY u.id DESC'+(search?' LIMIT 50':'')
  return {people:db.prepare(sql).all(me,me,me,me,me,...(search?[term,term]:[]))}
 }
 const other=q.id-100000
 check(Number.isSafeInteger(other)&&other!==me&&get('SELECT id FROM users WHERE id=?',other),'无法操作该用户')
 if(op==='chat'||op==='send'){
  check(get("SELECT 1 FROM links WHERE accepted=1 AND ((sender=? AND target=?) OR (sender=? AND target=?))",me,other,other,me),"只能与好友聊天")
  if(op==='send')run("INSERT INTO chat(sender,target,body,stamp) VALUES(?,?,?,?)",me,other,clean(q.body,1000),now)
  const filter=" FROM chat WHERE ((sender=? AND target=?) OR (sender=? AND target=?))"
  const sql="SELECT seq,sender+100000 AS sender,body,stamp"+filter
  const args=[me,other,other,me]
  if(Number.isSafeInteger(q.after)&&q.after>0&&get("SELECT 1 FROM chat WHERE seq=? AND ((sender=? AND target=?) OR (sender=? AND target=?))",q.after,...args)){
   run("INSERT INTO seenchat VALUES(?,?,?) ON CONFLICT(reader,peer) DO UPDATE SET lastseq=max(lastseq,excluded.lastseq)",me,other,q.after)
  }
  if(q.after>0)return {messages:db.prepare(sql+" AND seq>? ORDER BY seq LIMIT 100").all(...args,q.after)}
  return {messages:db.prepare(sql+" ORDER BY seq DESC LIMIT 100").all(...args).reverse()}
 }
 let result
 switch(op){
  case 'invite':result=run('INSERT OR IGNORE INTO links(sender,target) VALUES(?,?)',me,other);break
  case 'accept':result=run('UPDATE links SET accepted=1 WHERE sender=? AND target=? AND accepted=0',other,me);break
  case 'decline':result=run('DELETE FROM links WHERE sender=? AND target=? AND accepted=0',other,me);break
  case 'cancel':result=run('DELETE FROM links WHERE sender=? AND target=? AND accepted=0',me,other);break
  case 'remove':result=run('DELETE FROM links WHERE accepted=1 AND ((sender=? AND target=?) OR (sender=? AND target=?))',me,other,other,me);break
  default:check(false,'未知操作')
 }
 check(result.changes,'关系已变化，请刷新列表')
 return {}
}
function reply(line){
 try{return JSON.stringify(execute(JSON.parse(line)))}
 catch(e){return JSON.stringify({error:e.cause==='input'?e.message:'服务繁忙或数据异常，请重试'})}
}
const lan=process.argv.includes('--lan')
if(lan||process.argv.includes('--serve')){
 let count=0
 setInterval(()=>{count=0},60000).unref()
 const handler=(req,res)=>{
  if(req.method!=='POST'||req.url!=='/pine'||req.headers.origin||!req.headers['content-type']?.startsWith('application/json'))return res.writeHead(403).end()
  if(++count>300)return res.writeHead(429).end()
  let raw=''
  req.setEncoding('utf8')
  req.on('data',chunk=>{raw+=chunk;if(raw.length>12000)req.destroy()})
  req.on('end',()=>{res.setHeader('Content-Type','application/json; charset=utf-8');res.end(reply(raw))})
 }
 const server=lan?require('node:https').createServer({key:fs.readFileSync(path.join(dir,'host.key')),cert:fs.readFileSync(path.join(dir,'host.crt'))},handler):require('node:http').createServer(handler)
 server.listen(18765,lan?(process.env.PINE_BIND||'127.0.0.1'):'127.0.0.1')
}else{
 require('node:readline').createInterface({input:process.stdin}).on('line',line=>console.log(reply(line)))
}
