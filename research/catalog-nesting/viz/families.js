// The root remains split. A path identifies a position, not a catalog value.
"use strict";
const Families = (() => {
  const rows = [
    // branch (1-based), prime, roots, return, hit
    [1,17519,[1220,8495,13060,15644],3492,1368],
    [2,149111,[41140,95885,110150,126952],74362,31600],
    [3,106727,[15950,29240,32561,106330],7656,4908],
    [4,81157,[10010,30532,49850,77635],2932,2164],
    [1,263761,[18805,50498,210040,231800],32892,15084],
    [4,51659,[20555,30660,40080,43188],25732,2908],
    [4,162713,[27620,94435,115016,145310],81003,60483],
    [3,353,[30,120,272,315],166,25]
  ].map(([branch,p,roots,period,hit]) => ({branch,p,roots,period,hit}));
  const plans = {
    original: {name:"Four primes", size:"16", rows:rows.slice(0,4),
      start:5028081993684n, stride:60718349062008n},
    extended: {name:"Seven primes", size:"88", rows:rows.slice(0,7),
      start:19724687572068816279342732n, stride:28908289169876436693196824n},
    lift: {name:"Longer fourth branch", size:"88 + 3m", rows:rows.slice(0,7),
      start:464922831117524923716270666300n, stride:746672200968738483348580767096n,
      repeat:rows[5]},
    single: {name:"One prime", size:"4 + 3m", rows:rows.slice(7),
      start:9487n, stride:29216n, repeat:rows[7]}
  };
  function node(path,num=1n,den=1n) {
    return {path,num,den,branch:Number(path[1]||0),depth:path.length-1,children:[]};
  }
  function split(parent,row) {
    parent.row=row;
    parent.children=row.roots.map((root,i)=>
      node(parent.path+(i+1),parent.num*BigInt(root),parent.den*BigInt(row.p)));
  }
  function product(a,b) {
    const result=Array(a.length+b.length-1).fill(0n);
    a.forEach((v,i)=>b.forEach((w,j)=>{result[i+j]+=v*w}));
    return result;
  }
  // Coefficient s counts cuts with s internal nodes. Either stop or use
  // all four children. The single, unsplit root is excluded.
  function distribution(n) {
    if(!n.children.length)return [1n];
    return [n.branch?1n:0n,...n.children.map(distribution).reduce(product)];
  }
  function build(key,m=0) {
    const plan=plans[key];
    if(!plan || !Number.isSafeInteger(m) || m<0 || m>24)throw Error("Invalid display plan");
    const root=node("r");
    root.children=[1,2,3,4].map(i=>node("r"+i));
    if(key!=="single")for(const branch of root.children) {
      let level=[branch];
      for(const row of plan.rows.filter(r=>r.branch===branch.branch)){
        for(const n of level)split(n,row);
        level=level.flatMap(n=>n.children);
      }
    }
    if(plan.repeat) {
      let cursor=root.children[plan.repeat.branch-1];
      while(cursor.children.length)cursor=cursor.children[0];
      for(let j=0;j<m;j++) {
        split(cursor,plan.repeat);
        cursor=cursor.children[0];
      }
    }
    const nodes=[];
    function collect(n){nodes.push(n);n.children.forEach(collect)}
    collect(root);
    const counts=distribution(root);
    const total=counts.reduce((s,n)=>s+n,0n);
    const order=nodes.filter(n=>n.row).sort((a,b)=>a.depth-b.depth);
    const open=new Set();
    function setSize(splits){
      if(!Number.isInteger(splits)||!counts[splits])throw Error("Invalid split count");
      open.clear();
      for(const n of order.slice(0,splits-1))open.add(n.path);
    }
    setSize(counts.length-1);
    function toggle(n){
      if(!n.row)return;
      if(open.has(n.path)){
        for(const s of open)if(s.startsWith(n.path))open.delete(s);
      }else{
        for(let i=2;i<=n.path.length;i++)open.add(n.path.slice(0,i));
      }
    }
    function visible(n=root){
      const children=(!n.branch||open.has(n.path))?n.children.map(visible):[];
      const leaves=children.reduce((s,c)=>s+c.leaves,0)||1;
      return {node:n,children,leaves};
    }
    return {plan,root,nodes,counts,total,open,setSize,toggle,visible};
  }
  return {plans,build};
})();
if(typeof module!=="undefined")module.exports=Families;
