"use strict";
const assert=require("node:assert/strict");
const {join}=require("node:path");
const {readFileSync}=require("node:fs");
const {build,plans}=require("./families.js");
const {replay}=require("./certificates.js");

// Check the unshifted rational chart independently of the modular replay.
function gcd(x,y){
  while(y)[x,y]=[y,x%y];
  return x<0n?-x:x;
}
class Q {
  constructor(a,b=1n){
    a=BigInt(a);
    assert.notEqual(b,0n);
    const div=gcd(a,b)*(b<0n?-1n:1n);
    this.a=a/div;this.b=b/div;
  }
  add(y){y=q(y);return new Q(this.a*y.b+y.a*this.b,this.b*y.b)}
  sub(y){return this.add(q(y).mul(-1))}
  mul(y){y=q(y);return new Q(this.a*y.a,this.b*y.b)}
  div(y){y=q(y);return new Q(this.a*y.b,this.b*y.a)}
  pow(n){return new Q(this.a**BigInt(n),this.b**BigInt(n))}
}
const q=x=>x instanceof Q?x:new Q(x);
function checkChart(seed){
  const [a,b,c,d,e]=seed.map(q),k=new Q(9,7n);
  const s=k.add(b.add(c).div(a)),z=b.sub(c).div(a),h=b.add(c).add(d).div(a.mul(s));
  const u=h.sub(1),v=k.pow(3).mul(h);
  const A=q(2).mul(q(1).sub(u.pow(4)).add(v.pow(4)));
  const B=q(8).mul(v.pow(3).sub(k.mul(u.pow(3).add(1))));
  const D=s.sub(k).pow(2).mul(3).add(z.pow(2)).div(s.mul(2));
  assert.notEqual(D.mul(v).a,0n);
  const t0=A.mul(s).mul(2).add(B).div(D.mul(2)),w0=z.mul(t0.pow(2).sub(A));
  function chart(t){
    const R=D.sub(t.mul(s)),L=t.pow(2).sub(A);
    const S=B.sub(t.mul(2).mul(R)).sub(s.mul(L)),Y=t.mul(S).add(R.mul(L));
    const M=S.sub(k.mul(L));
    return {x:L.mul(2),M,y:k.mul(L).add(u.mul(S)).mul(2),top:L.add(v.mul(S)).mul(2),
      F:S.mul(Y).mul(2).sub(M.pow(2).mul(3))};
  }
  const {x,M,y,top,F}=chart(t0);
  assert.notEqual(w0.a,0n);
  assert.deepEqual(F,w0.pow(2));
  assert.deepEqual([x,M.add(w0),M.sub(w0),y,top],seed.map(n=>x.mul(n).div(a)));
  // A polynomial of degree at most eight vanishing at nine points is zero.
  for(let i=-4;i<=4;i++){
    const {x,M,y,top,F}=chart(q(i));
    const middle=M.pow(4).add(M.pow(2).mul(F).mul(6)).add(F.pow(2)).mul(2);
    assert.deepEqual(x.pow(4).add(middle).add(y.pow(4)),top.pow(4));
  }
}
checkChart([-9429145,9511740,-5884542,6325290,11723519]);
checkChart([-9429145,6325290,-5884542,9511740,11723519]);
console.log("PASS: exact chart and seed identities, both placements");

const catalog=new Set(readFileSync(join(__dirname,"../../../data/primitive-20m.csv"),"utf8").split(/\r?\n/));
for(const [key,plan] of Object.entries(plans)){
  for(const {roots,p} of plan.rows)assert(catalog.has([...roots,p].join(",")));
  const base=build(key);
  const log=[...replay(base)];
  if(key==="original")assert.match(log.at(-1),/210 node pairs.*120 leaf pairs/);
  if(key==="extended")assert.match(log.at(-1),/6786 node pairs.*3828 leaf pairs/);
  if(key==="lift")assert.match(log.at(-2),/1566042586/);
  if(key==="single")assert.match(log.at(-1),/10944/);
  console.log(key,log.join("\n"));
  for(const extra of plan.repeat?[0,1,4,24]:[0]){
    const tree=build(key,extra);
    const size={original:16,extended:88,lift:88+3*extra,single:4+3*extra}[key];
    assert.equal(tree.visible().leaves,size);
    assert.equal(tree.nodes.length,1+4*((size-1)/3));
    for(let s=1;s<tree.counts.length;s++){
      assert(tree.counts[s]>0n);
      tree.setSize(s);
      assert.equal(tree.visible().leaves,1+3*s);
    }
    for(const n of tree.nodes.filter(n=>n.row)){
      tree.toggle(n);
      assert.equal(tree.visible().leaves,4+3*tree.open.size);
      tree.toggle(n);
      assert.equal(tree.visible().leaves,4+3*tree.open.size);
    }
  }
}
// Independently enumerate the stopping choices by depth, without polynomials.
function sizes(depth){
  if(!depth)return [1];
  const sub=sizes(depth-1),result=[1];
  for(const a of sub)for(const b of sub)for(const c of sub)for(const d of sub)
    result.push(a+b+c+d);
  return result;
}
const one=sizes(1),two=sizes(2),three=sizes(3);
const hist=Array(30).fill(0n);
for(const a of two)for(const b of one)for(const c of one)for(const d of three)
  hist[(a+b+c+d-1)/3]++;
const full=build("extended");
assert.deepEqual(hist,full.counts);
assert.equal(full.total,5679496n);
assert.equal(hist[17],806676n);
assert.equal(hist[5],205n);
assert.equal(hist[29],1n);
assert.equal(build("original").total,16n);
assert.throws(()=>build("lift",25));
assert.throws(()=>build("single",-1));
const broken=build("extended");
broken.nodes.find(n=>n.path==="r11").num=0n;
broken.nodes.find(n=>n.path==="r12").num=0n;
assert.throws(()=>[...replay(broken)],/Unseparated pair/);
console.log("PASS: all 29 sizes; 5679496 distinct stopping choices");
