
"use strict";
const $=id=>document.getElementById(id);
const fmt=x=>BigInt(x).toLocaleString("en-US");
const exponent=["","","²","³","⁴","⁵"];
const term=(x,p)=>fmt(x)+exponent[p];
const exact=x=>fmt(x).replaceAll(",",",<wbr>");
const gcd=(a,b)=>b?gcd(b,a%b):a;
const factor=(d,roots)=>roots.reduce((a,x)=>gcd(a,BigInt(x)),BigInt(d));
const preview=(d,roots,p)=>`${term(d,p)} = ${roots.map(x=>term(x,p)).join(" + ")}`;
const labels={2:"Squares",3:"Cubes",4:"Fourth powers",5:"Fifth powers"};
const strokes={
  right:"m9 6 6 6-6 6",down:"m6 9 6 6 6-6",x:"m6 6 12 12M6 18 18 6",plus:"M5 12h14M12 5v14",minus:"M5 12h14",
  database:"M4 6a8 3.5 0 1 0 16 0 8 3.5 0 1 0-16 0v12a8 3.5 0 0 0 16 0V6M4 12a8 3.5 0 0 0 16 0",
  tree:"M10 3h4v4h-4zM12 7v5m-8 4v-4h16v4m-8-4v4M2 16h4v4H2zm8 0h4v4h-4zm8 0h4v4h-4z",
  merge:"M3 3h5v5H3zm13 0h5v5h-5zM5.5 8v3l6.5 5 6.5-5V8M9 16h6v5H9z",
  hub:"M3 3h4v4H3zm14 0h4v4h-4zM3 17h4v4H3zm14 0h4v4h-4zM7 7l3 3m4 0 3-3M7 17l3-3m4 0 3 3M10 10h4v4h-4z",
  info:"M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M12 11v6M12 7v.2",
  filter:"M3 8h4m4 0h10M3 16h10m4 0h4M7 6h4v4H7zm6 8h4v4h-4z",
  build:"M12 2 2 8l10 6 10-6zM2 12l10 6 10-6M2 16l10 6 10-6",
  list:"M4 6h1m4 0h11M4 12h1m4 0h11M4 18h1m4 0h11",
  fit:"M4 9V4h5m6 0h5v5m0 6v5h-5m-6 0H4v-5",
  reset:"M4 11a8 8 0 1 1 1 6M4 4v7h7",undo:"M8 5 3 10l5 5M3 10h11q6 0 6 6v3",
  collapse:"M4 4h16M4 20h16M8 8l4 4 4-4M8 16l4-4 4 4",
  more:"M5 12h.5m6.25 0h.5m6.25 0h.5",check:"m5 12 5 5L20 6",
  choice:"M4 4v10q0 5 5 5h11m-4-4 4 4-4 4M4 13q0-5 6-5h10m-4-4 4 4-4 4",
  route:"M3 19h6v-6h6V7h6M16 3h5v5",repeat:"M3 8h17l-4-4m5 12H4l4 4",
  zero:"M20 12a8 9 0 1 1-16 0 8 9 0 1 1 16 0M6 18 18 6",
  isolated:"M12 8a4 4 0 1 1 0 8 4 4 0 1 1 0-8M12 2v2m0 16v2M2 12h2m16 0h2"
};
function icon(name){
  return `<svg class="icon" aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="${strokes[name]}"/></svg>`;
}
document.querySelectorAll("[data-icon]").forEach(el=>el.outerHTML=icon(el.dataset.icon));

const filters={all:"All",nested:"Nested",choices:"Choices",repeated:"Repeated",isolated:"Isolated",shared:"Shared",zero:"Zero",library:"Bundled"};
const curated=[
  ["5463","Split twice","tree"],["31127","Two choices","choice"],["5640243","Five choices","choice"],
  ["18590607","Six choices","choice"],
  ["325193","Repeated term","repeat"],["422481","Zero term","zero"],["12197457","Zero choice","zero"],
  ["14314293","Near symmetry","choice"],["124609","Four branches","build"],
  ["1285200","Many parents","merge"],["1951600","Many parents","merge"],["142800","Many parents","merge"],["241651","Isolated split","isolated"],
  ["279553","Isolated split","isolated"],
  ["10496817","Six levels","route"]
];
let key,snapshot,entries,example,model,tree,path,hub,reduced=false,mode="tree",construction=0,history=[];
let quartic="p4-20m",noticeTimer;
const diagram=createDiagram(activateNode);
const partial=()=>!!snapshot.zero_root_tops;
const byPath=p=>tree.nodes.find(n=>n.path===p);
const powersOf=r=>BigInt(r)**BigInt(model.p);
const valueName=root=>term(root,model.p);
const hasChoice=n=>model.options(n.root).length>0;
const ancestry=address=>Array.from(address,(_,i)=>address.slice(0,i+1));
const walk=address=>ancestry(address).map(a=>valueName(byPath(a).root)).join(" → ");
const toRows=items=>items.map(([a,b])=>`<div class="detailRow"><span>${a}</span><b>${b}</b></div>`).join("");
const pressed=(button,on)=>button.setAttribute("aria-pressed",String(on));
function countLeaves(){
  const m=new Map();
  for(const n of tree.leaves)m.set(n.root,(m.get(n.root)||0)+1);
  return m;
}
function notice(text){
  $("notice").textContent=text;
  $("notice").hidden=false;
  clearTimeout(noticeTimer);
  noticeTimer=setTimeout(()=>$("notice").hidden=true,4100);
}
// A filtered example should open on a tuple that actually exhibits the feature.
const matches={
  nested:t=>t.some(x=>snapshot.rules[x]),
  repeated:t=>new Set(t).size<4,
  zero:t=>t.includes(0),
  shared:t=>t.includes(snapshot.shared_child.root)
};
function getEntries(){
  const {rules,shared_child:sample,examples}=snapshot;
  const list=[], names=new Map(curated.map(([root,name,symbol])=>[root,[name,symbol]]));
  // Only the supplied hub statistic describes all parents in the large inputs.
  if(sample.distinct_parents>1)list.push({id:partial()?String(sample.root):"hub",root:String(sample.root),name:"Many parents",symbol:"merge",tags:["shared"],hub:true});
  for(const [root,choices] of Object.entries(rules)){
    const tags=["nested","repeated","zero"].filter(tag=>choices.some(matches[tag]));
    if(choices.length>1)tags.push("choices");
    if(String(examples.isolated_split)===root)tags.push("isolated");
    if(sample.distinct_parents>1&&sample.sample.includes(+root))tags.push("shared");
    let [name,symbol]=names.get(root)||[];
    if(!name){
      [name,symbol]=+root===snapshot.deepest_path[0]&&snapshot.deepest_path.length>2?["Longest path","route"]:
        choices.length>1?[`${choices.length} choices`,"choice"]:
        tags.includes("nested")?["Nested split","tree"]:tags.includes("isolated")?["Isolated split","isolated"]:["One split","tree"];
    }
    list.push({id:root,root,name,symbol,tags});
  }
  if(partial()){
    const rank=root=>{const i=curated.findIndex(row=>row[0]===root);return i<0?100:i};
    list.sort((a,b)=>rank(a.root)-rank(b.root));
  }
  return list;
}
function listExamples(){
  const filter=$("filter").value;
  const visible=entries.filter(e=>{
    if(filter==="library")return true;
    if(filter==="shared")return e.tags.includes("shared");
    return (!partial()||curated.some(([r])=>e.root===r))&&(filter==="all"||e.tags.includes(filter));
  });
  $("examples").innerHTML=visible.map(e=>`<button data-example="${e.id}" aria-current="${!construction&&example===e.id}" title="${e.name} · ${term(e.root,snapshot.p)}">
    ${icon(e.symbol)}<span>${e.name}</span><b>${fmt(e.root)}</b></button>`).join("")||
    '<p>No matching example is included in this set.</p>';
  $("examples").scrollTop=0;
  return visible;
}
function distribution(){
  const depths=Object.entries(snapshot.depth_histogram);
  const max=Math.max(...depths.map(([,n])=>n));
  const many=depths.length>8;
  return `<div class="row"><span>Depth distribution</span>${icon("info")}</div>
    <div class="bars ${many?"many":""}">${depths.map(([d,n],i)=>`<span class="bar" title="Depth ${d} · ${fmt(n)} roots">
      <i style="height:${43*n/max}px"></i>${!many||!i||i===depths.length-1||!(d%5)?d:"&nbsp;"}</span>`).join("")}</div>
    <small>${fmt(snapshot.distinct_tops)} roots with a split${partial()?" · full input":""}</small>`;
}
function setData(name,keep=false) {
  const prior=example;
  key=name;snapshot=SNAPSHOTS[key];
  if(snapshot.p===4)quartic=key;
  for(const el of $("powers").children)pressed(el,el.dataset.p===String(snapshot.p));
  $("snapshot").innerHTML=Object.entries(SNAPSHOTS).filter(([,s])=>s.p===snapshot.p).map(([id,s])=>
    `<option value="${id}" ${id===key?"selected":""}>${s.zero_root_tops?"Curated":"Exhaustive"} ≤ ${fmt(s.limit)}</option>`).join("");
  $("snapshot").disabled=snapshot.p!==4;
  entries=getEntries();
  $("filter").innerHTML=Object.entries(filters).filter(([id])=>id==="all"||(id==="library"&&partial())||entries.some(e=>e.tags.includes(id))).map(([id,label])=>`<option value="${id}">${partial()&&id==="all"?"Featured":label}</option>`).join("");
  $("stats").innerHTML=distribution();
  const start=partial()?"5463":({2:"5",3:"7",4:"353",5:"144"})[snapshot.p];
  const next=keep&&entries.some(e=>e.id===prior)?prior:start;
  if(partial()&&!curated.some(([r])=>r===next))$("filter").value="library";
  listExamples();
  pick(next);
}
function startingModel(root,match){
  const which=match?snapshot.rules[root].findIndex(match):0;
  return new SplitModel(snapshot,root,which);
}
function loadParent(root){
  hub.parent=root;
  model=startingModel(root,matches.shared);
}
function pick(id,k=0,selectedModel=null){
  example=id;construction=k;hub=null;history=[];mode="tree";path="r";reduced=false;
  const entry=entries.find(e=>e.id===example);
  if(k){
    const sample=SplitModel.construct(snapshot.p,k);
    model=new SplitModel(sample,sample.root);
  }else if(entry.hub){
    const sample=snapshot.shared_child;
    hub={child:String(sample.root),parents:sample.sample.map(String)};
    loadParent(hub.parents[0]);
  }else{
    const route=snapshot.deepest_path;
    const onRoute=route[0]===+entry.root?t=>t.includes(route[1]):undefined;
    model=selectedModel||startingModel(entry.root,matches[$("filter").value]||onRoute);
  }
  for(const el of $("examples").children)el.setAttribute("aria-current",String(!k&&el.dataset.example===id));
  $("build").setAttribute("aria-current",String(!!k));
  $("notice").hidden=true;
  render();
}
function snapshotText(){
  if(construction)return `Construction · ${construction} levels available · ${4**construction} terms at full depth`;
  return partial()?`Curated branches · conditional counts through ${fmt(snapshot.limit)}`:
    `Exhaustive · ${labels[snapshot.p].toLowerCase()} through root ${fmt(snapshot.limit)}`;
}
function currentRoute(){
  if(construction||hub||model.root!==String(snapshot.deepest_path[0])||snapshot.deepest_path.length<3)return [];
  const paths=["r"];
  for(const v of snapshot.deepest_path.slice(1)){
    const n=byPath(paths.at(-1)).children.find(a=>byPath(a).root===String(v));
    if(!n)break;
    paths.push(n);
  }
  return paths;
}
function instruction(route) {
  if(hub)return `Choose a parent to see its equation. Each arrow points to the same term, <b>${valueName(hub.child)}</b>. Totals use the selected parent only.`;
  if(!byPath(path).expanded)return "This term is folded. Expand it to replace one power with four smaller powers.";
  if(construction)return `Built by scaling a known identity. At ${construction} ${construction===1?"level":"levels"}, the complete tree has 4${["","¹","²","³"][construction]} = ${4**construction} terms.`+
    (tree.nodes.length>25?" Drag to explore or use Fit for the whole tree.":"");
  if(route.length===1)return "This choice leaves the highlighted path. Resume the path to switch to the required equation.";
  if(route.length)return `Step ${route.length-1} of ${snapshot.deepest_path.length-1} on one longest path. Each split adds three terms and keeps the other branches.`;
  if(example==="124609")return tree.depth===2&&tree.leaves.length===16?
    `The 16 terms have only 10 different roots. ${mode==="tree"?'<button data-mode="shared">See which paths meet</button>.':"Select a repeated root to trace its paths."}`:
    "124,609 = 353². All four branches can split again. Try the next level to see which roots repeat.";
  if(mode==="shared")return "Equal positive roots share a node. A multiplier counts occurrences. Select a node to trace its paths.";
  if(example==="5463")return tree.depth===1?
    'Only <b>1,412⁴</b> can split again here. Select its <b>+</b> to replace one term with four.' :
    'The four new terms replace 1,412⁴. The other three stay in place, so the total now has <b>seven terms</b>.';
  if(example===String(snapshot.examples.isolated_split))return "An isolated split in this input. The top has no parent, and its four children have no other parent or further split.";
  if(example==="14314293"&&path==="r")return "The outer and inner pairs of squared roots nearly balance. <button data-shape>Compare the exact sums</button>.";
  if(example==="325193")return "Both copies of 244,580⁴ contribute to the sum. Switch to Shared nodes to see their combined count.";
  if(example==="12197457"||example==="422481")return model.identity(path).roots.includes("0")?
    "Zero adds nothing to the sum, but still occupies one of the four places.":"All four terms are positive in this choice. The other choice includes zero.";
  if(example==="5640243"&&path==="r")return "Five different ways to split this root. One is primitive and four are scaled. Choose one equation at a time.";
  if(example==="31127")return "This root has two primitive equations. Select a choice to replace all four terms together.";
  if(model.options(byPath(path).root).length>1)return "Each choice is a complete equation. Switch choices to replace all four terms together.";
  if(tree.leaves.some(hasChoice))return "Select a plus sign to expand that occurrence. The other terms stay in place.";
  return "These four powers make the selected sum. Select a term to check its value.";
}
function showIdentity(route){
  $("shape").hidden=model.p!==2&&model.p!==4;
  const ident=model.identity(path),n=byPath(path);
  const options=model.options(n.root), scaled=ident.gcd!=="1";
  $("crumbs").innerHTML=ancestry(path).map(a=>{
    const text=`${a==="r"?hub?"Parent ":construction?"Built from ":"Start " :""}${valueName(byPath(a).root)}`;
    return a===path?`<span>${text}</span>`:`<button data-jump="${a}">${text}</button>${icon("right")}`;
  }).join("");
  $("choice").hidden=hub!==null||options.length<2;
  $("choice").innerHTML=`Choice ${n.choice+1} of ${options.length} ${icon("down")}`;
  $("reduce").hidden=!scaled;
  $("reduce").textContent=reduced?"Show original":"Reduce ÷ "+fmt(ident.gcd);
  pressed($("reduce"),reduced);
  $("gcd").innerHTML=(scaled?"Scaled":"Primitive")+" · gcd "+fmt(ident.gcd)+" "+icon("info");
  const root=reduced?ident.reducedRoot:ident.root,roots=reduced?ident.reducedRoots:ident.roots;
  const equation=$("equation");
  equation.classList.toggle("wide",preview(root,roots,model.p).length>47);
  equation.innerHTML=`<span>${valueName(root)}</span>`+roots.map((x,i)=>{
    const label=valueName(x);
    const child=!reduced&&!hub&&n.expanded?byPath(path+i):null;
    const value=child&&hasChoice(child)?`<button data-toggle="${child.path}" title="${child.expanded?"Collapse":"Split"} this occurrence">${label}</button>`:
      `<span class="${hub?.child===x?"accent":""}">${label}</span>`;
    return `<span class="operand"><span class="operator ${i?"":"equals"}">${i?"+":"="}</span>${value}</span>`;
  }).join(" ");
  $("guide").innerHTML=reduced?`Multiply each root by <b>${fmt(ident.gcd)}</b> to recover the original. The sum scales by ${valueName(ident.gcd)} = ${exact(powersOf(ident.gcd))}. The diagram keeps the original terms.`:instruction(route);
}

function render(actions=true){
  tree=model.tree();
  while(!byPath(path)||!hasChoice(byPath(path)))path=path.slice(0,-1);
  const route=currentRoute();
  showIdentity(route);
  const expandable=tree.leaves.filter(hasChoice);
  const root=byPath("r");
  $("hubCount").hidden=!hub;
  if(hub)$("hubCount").textContent=`${hub.parents.length} sample parents of ${fmt(hub.child)} · ${snapshot.shared_child.distinct_parents} in the full input`;
  document.querySelector(".viewMode").hidden=!!hub;
  document.querySelector(".tools").hidden=!!hub;
  for(const el of document.querySelectorAll(".viewMode button"))pressed(el,el.dataset.mode===mode);
  $("undo").disabled=!model.canUndo;
  $("collapse").disabled=!root.expanded;
  $("reset").disabled=false;
  const bar=$("actions");
  let next="";
  if(hub)next=`<button class="cta" id="openParent">Explore ${valueName(hub.parent)} ${icon("right")}</button>`;
  else if(!root.expanded)next=`<button class="cta" data-toggle="r">${icon("plus")} Expand ${valueName(root.root)}</button>`;
  else if(route.length) {
    const done=route.length===snapshot.deepest_path.length;
    const nextNode=byPath(route.at(-1));
    next=`<button id="follow" class="cta" ${done?"disabled":""}>${done?"Path complete":nextNode.expanded?"Resume path":`Split ${valueName(nextNode.root)}`} ${icon(done?"check":"right")}</button>`;
  }else if(expandable.length>1)next=`<button id="nextLevel" class="cta">${icon("tree")} Expand next level</button>`;
  else if(expandable.length===1)next=`<button class="cta" data-toggle="${expandable[0].path}">${icon("plus")} Split ${valueName(expandable[0].root)}</button>`;
  else if(mode==="tree"&&tree.leaves.filter(n=>n.root!=="0").length>new Set(tree.leaves.filter(n=>n.root!=="0").map(n=>n.root)).size)
    next=`<button class="chip" data-mode="shared">${icon("merge")} Group equal terms</button>`;
  else if(path!=="r")next=`<button class="chip" data-jump="r">${icon("undo")} Original equation</button>`;
  else next=`<button class="chip" data-calculation>${icon("list")} Leaf values</button>`;
  bar.innerHTML=next;
  const leaves=countLeaves();
  const totals=$("totals");
  Object.assign(totals.dataset,{original:String(tree.original),sum:String(tree.sum),terms:tree.leaves.length,depth:tree.depth,distinct:leaves.size});
  totals.innerHTML=`<span class="metric"><small>Original power</small><b>${exact(tree.original)}</b></span>
    <span class="equal" aria-label="equals">=</span>
    <span class="metric result"><small>Leaf sum ${icon("check")}</small><b>${exact(tree.sum)}</b></span>
    <span class="metric count"><small>Terms</small><b>${tree.leaves.length}</b></span>
    <span class="metric count"><small>Distinct</small><b>${leaves.size}</b></span>
    <span class="metric count"><small>Depth</small><b>${tree.depth}</b></span>`;
  $("scope").innerHTML=icon("database")+snapshotText();
  $("announcement").textContent=`${walk(path)}, ${tree.leaves.length} terms. Depth ${tree.depth}. Both sums equal ${fmt(tree.sum)}.`;
  diagram.render({tree,model,selected:path,shared:mode==="shared",hub,route},actions);
}
function change(action,next,focus=false){
  const old=path;
  let changed;
  try {changed=action()}catch(e){notice(e.message);return}
  if(!changed)return;
  history.push(old);
  path=typeof next==="function"?next(changed):next;
  reduced=false;
  render();
  if(focus)diagram.focus(path);
}
function toggle(addr){
  const n=byPath(addr);
  if(!n)return;
  if(!hasChoice(n))return inspectOccurrences([addr]);
  change(()=>model.toggle(addr),n.expanded&&addr!=="r"?addr.slice(0,-1):addr);
  diagram.focus(addr);
}
function activateNode(el){
  const {parent,paths}=el.dataset;
  if(hub){
    if(!parent)return stats();
    loadParent(parent);reduced=false;render();
    $("graph").querySelector(`[data-parent="${parent}"]`)?.focus({preventScroll:true});
  }else if(mode==="shared")inspectOccurrences(paths.split(" "));
  else toggle(el.dataset.path);
}
function undo(){
  if(!model.undo())return;
  path=history.pop()||"r";reduced=false;
  render();
}
function jump(addr) {
  path=addr;reduced=false;render(false);
  diagram.focus(addr);
}
function dialog(title,html){
  $("heading").textContent=title;
  $("content").innerHTML=html;
  if(!$("detail").open)$("detail").showModal();
  $("content").scrollTop=0;
  $("close").focus({preventScroll:true});
}
function choice(addr) {
  const {choice:index,root}=byPath(addr);
  dialog("Choose one equation",`<p>Each row gives a complete replacement for ${valueName(root)}. Switching removes any branches below this occurrence. Previous restores them.</p>
    <div class="choiceList">${model.options(root).map((t,i)=>{
      const g=factor(root,t);
      return `<button data-choice="${i}" data-addr="${addr}" aria-pressed="${index===i}">
        <span class="row"><b>Choice ${i+1}</b><span>${g===1n?"Primitive":"Scaled × "+fmt(g)}</span>${index===i?icon("check"):""}</span>
        <span class="math">${preview(root,t,model.p)}</span></button>`;
    }).join("")}</div>`);
}
function explainGcd(){
  const {root,roots,gcd:g,reducedRoot,reducedRoots}=model.identity(path);
  const scaled=g!=="1";
  dialog(scaled?"A scaled equation":"A primitive equation",`<p>The greatest common divisor (gcd) is the largest integer dividing all five roots, including the parent.</p>
    <div class="mathBlock">gcd(${[root,...roots].map(fmt).join(", ")}) = ${fmt(g)}</div>
    ${scaled?`<p>Divide all five roots by ${fmt(g)}. The new equation has the same exponent.</p>
      <div class="mathBlock">${preview(reducedRoot,reducedRoots,model.p)}</div>
      ${toRows([root,...roots].map((x,i)=>[`${fmt(x)} ÷ ${fmt(g)}`,fmt([reducedRoot,...reducedRoots][i])]))}
      <p>To restore the original power, multiply the reduced sum by ${valueName(g)}.</p>
      <div class="mathBlock">${exact(powersOf(reducedRoot))} × ${exact(powersOf(g))} = ${exact(powersOf(root))}</div>
      <p>Reduction changes the equation preview only. The leaf sum counts the original terms.</p>`:
    "<p>The only shared divisor is 1. We call this particular split primitive. Other choices for the same parent may have different divisors.</p>"}`);
}
function showShape(){
  const {e,roots,q,product,image,n,fixed,delta,ray,squares}=model.shape(path,reduced);
  const [x,y,z,w]=q,quartic=model.p===4;
  const tuple=t=>"("+t.map(exact).join("; ")+")";
  const max=x+w>y+z?x+w:y+z;
  const width=v=>Number(v*1000000n/max)/10000;
  const pair=(label,a,b)=>`<div class="shapePair">${label} = ${exact(a)} + ${exact(b)} = <b>${exact(a+b)}</b></div>
    <div class="shapeBar" aria-hidden="true"><i style="width:${width(a)}%"></i><i style="width:${width(b)}%"></i></div>`;
  const census=snapshot.shapes;
  dialog("Quaternion shape",`<p>${quartic?"Square the four roots":"Take the four roots"} in descending order. The first coordinate is the real part.</p>
    <div class="mathBlock">${quartic?roots.map(r=>term(r,2)).join("; ")+"<br>":""}q = ${tuple(q)}<br>
      N(q) = x² + y² + z² + w² = ${valueName(e)} = ${exact(n)}</div>
    <h3>Outer and inner pairs</h3>
    ${pair("x + w",x,w)}${pair("y + z",y,z)}
    ${toRows([["Absolute difference",exact(delta)]])}
    <p>${fixed?"Equal sums: the transformed shape is exactly 2q.":"Unequal sums: the transformed shape is not 2q."}
    ${quartic?"After removing any common factor from the roots, exactly one root is odd (fourth powers are 0 or 1 modulo 16). The two sums then have opposite parity.":""}</p>
    ${census&&e===BigInt(census.closest.top)?`<p>Smallest relative difference in the ${fmt(census.primitive)} primitive splits through ${fmt(snapshot.limit)}:
      ${exact(delta)} / ${exact(e*e)} ≈ ${(Number(delta)/Number(e*e)*1e6).toFixed(3)} parts per million.</p>`:""}
    <h3>Multiply on the right by (1, 1, 1, 1)</h3>
    <div class="mathBlock">q · r = ${tuple(product)}<br>N(q · r) = 4 N(q) = ${exact(4n*n)}</div>
    <p>Sort the absolute values: ${tuple(image)}.
      ${quartic?`${squares} of 4 are perfect squares. ${squares===4?"The result gives a sum of four fourth powers.":"This product does not give a new fourth-power representation."}`:""}</p>
    <h3>Projected direction</h3>
    <p>${ray?`Consecutive differences (x − y, y − z, z − w), divided by their gcd: <b>${tuple(ray)}</b>. Adding the same amount to each coordinate or scaling the tuple leaves this direction unchanged.`:"All coordinates are equal. The projection is the origin, with no direction."}</p>
    ${census?`<p>Through root ${fmt(snapshot.limit)}, including splits with zero: ${fmt(census.distinct_rays)} distinct directions from ${fmt(census.primitive)} primitive splits. This is a finite count, not a uniqueness rule.</p>`:""}`);
}
function calculation(){
  const counts=countLeaves(),positive=[...counts].filter(([x])=>x!=="0");
  const summed=Array.from(counts,([x,n])=>[
    (n===1?"":n+" × ")+valueName(x),exact(BigInt(n)*powersOf(x))]);
  const current=model.identity(path);
  dialog("Check the sum",`<p>Every split replaces one term with four, adding three terms. Count one term for each leaf, including each zero.</p>
    <div class="mathBlock">${valueName(model.root)} = ${Array(model.p).fill(fmt(model.root)).join(" × ")} = ${exact(tree.original)}</div>
    <h3>Leaf contributions</h3>${toRows(summed)}
    <div class="detailRow sum"><span>Leaf sum</span><b>${exact(tree.sum)}</b></div>
    <div class="mathBlock">1 + 3 × ${(tree.leaves.length-1)/3} = ${tree.leaves.length} terms</div>
    <p>${counts.size} distinct values, including ${positive.length} positive values. Zero occurs ${counts.get("0")||0} times. ${positive.filter(([,n])=>n>1).length} positive values occur more than once.</p>
    <p>Depth ${tree.depth} counts the splits on the longest visible path. Other branches can be shorter.</p>
    <details><summary>Multiply out the selected equation</summary>${[current.root,...current.roots].map(x=>
      `<div class="mathBlock">${valueName(x)} = ${Array(model.p).fill(fmt(x)).join(" × ")} = ${exact(powersOf(x))}</div>`).join("")}</details>`);
}
function inspectOccurrences(paths){
  const first=byPath(paths[0]),amount=paths.filter(a=>!byPath(a).expanded).length;
  const x=first.root,opt=model.options(x);
  const terminal=construction?"The construction ends here.":partial()?"No further split is listed for this child in the selected branches.":"There is no split for this root in the exhaustive range.";
  dialog(valueName(x)+" · "+(paths.length===1?"one occurrence":paths.length+" occurrences"),
    `<div class="mathBlock">${valueName(x)} = ${Array(model.p).fill(fmt(x)).join(" × ")} = ${exact(powersOf(x))}</div>
    <p>${opt.length?"Select an occurrence to change that branch alone.":terminal} ${x==="0"?"Zero is counted as a term and kept apart from shared positive roots.":""}</p>
    <p>${amount} ${amount===1?"copy counts":"copies count"} directly in the leaf sum. ${amount<paths.length?"Expanded copies contribute through their children.":""}</p>
    ${paths.map(addr=>{
      const n=byPath(addr);
      return `<section class="path"><b>${walk(addr)}</b>
        <p>${addr==="r"?"Original root":"Branch positions "+addr.slice(1).split("").map(x=>+x+1).join(" → ")} · ${n.expanded?"expanded":"leaf"}</p>
        ${opt.length?`<p class="math">${preview(n.root,opt[n.choice],model.p)}</p>`:""}
        <div class="row">${opt.length?`<button class="chip" data-toggle="${addr}">${n.expanded?"Collapse":"Expand"} here</button>`:""}
        ${opt.length>1?`<button class="chip" data-options="${addr}">Choose split</button>`:""}
        <button class="link" data-trace="${addr}">Show in tree ${icon("right")}</button></div></section>`;
    }).join("")}`);
}
function stats(){
  const s=snapshot;
  const metrics=[["Maximum root",s.limit],["Roots with a split",s.distinct_tops],["Different equations",s.alternatives],["Multiple choices",s.counts.multiple_choices||0],["A child can split",s.counts.nested||0],["A repeated child",s.counts.repeated_child||0],["Isolated splits",s.counts.isolated_split||0]];
  dialog(labels[s.p]+" · data coverage",`<p>${partial()?
    `Counts describe the full input through ${fmt(s.limit)} and assume the supplied tables are complete. These counts include scaled identities and zero terms, unlike the positive-only nesting census. The viewer contains ${Object.keys(s.rules).length} selected roots with their descendant splits. A root missing from this selection could have a split.`:
    `Every nonnegative sorted split with parent at most ${fmt(s.limit)} is included. Each child is strictly smaller than its parent.`}</p>
    ${toRows(metrics.map(([key,n])=>[key,fmt(n)]))}
    <h3>Depth distribution</h3><p>Each top counts once at its longest available path, across all choices. Very small counts appear as thin marks.</p>
    <div class="histogram">${Object.entries(s.depth_histogram).map(([d,n])=>`<div><span>Depth ${d}</span><i style="width:${100*n/Math.max(...Object.values(s.depth_histogram))}%"></i><b>${fmt(n)}</b></div>`).join("")}</div>
    <h3>Incoming parents</h3><p>${fmt(s.shared_child.root)} has ${s.shared_child.distinct_parents} distinct ${s.shared_child.distinct_parents===1?"parent":"parents"} in this input. Each parent counts once even if the child repeats. Zero is excluded.</p>
    <p>An isolated split has one choice and no incoming parent. All four children are positive, have no further split, and have no other parent in this input.</p>
    <p>Limits vary by exponent. Raw totals do not measure how common splits are across different ranges.</p>`);
}
function builder(){
  const s=SplitModel.construct(snapshot.p,1);
  dialog("Build a tree",`<p>This construction uses a positive identity and scales its roots at each level. It is independent of the snapshot counts.</p>
    <div class="mathBlock">${preview(s.root,s.rules[s.root][0],s.p)}</div>
    <p>Choose the number of levels to make available. The diagram starts with one split. Use <b>Expand next level</b> to continue.</p>
    <div class="choiceList">${[1,2,3].map(k=>`<button data-construct="${k}"><b>${k} ${k===1?"level":"levels"} · ${4**k} terms at full depth</b>
      <span class="math">Root ${fmt(s.root)}${["","¹","²","³"][k]} = ${fmt(BigInt(s.root)**BigInt(k))}</span></button>`).join("")}</div>
    <p>With three levels, this construction has 85 occurrences including parents. Other splits may be possible.</p>`);
}
function help(){
  dialog("How to explore a split",`<p>A power such as 3⁴ means 3 × 3 × 3 × 3 = 81. A split replaces one power by four smaller powers with exactly the same total.</p>
    <h3>Try a different exponent</h3>
    <div class="choiceList">${[2,3,4,5].map(p=>{
      const s=SplitModel.construct(p,1);
      return `<button data-demo="${p}"><b>${labels[p]}</b><span class="math">${preview(s.root,s.rules[s.root][0],p)}</span></button>`;
    }).join("")}</div>
    <h3>Follow a branch</h3><p>Use + to split a term and − to fold it back. The equation follows the selected branch. Use the root path above it to go back without removing terms.</p>
    <p>Choices are alternative equations. Use one whole row for each occurrence. A second split gives seven summands, so the resulting sum has more than four terms.</p>
    <p>In <b>Tree</b>, repeated terms are separate. In <b>Shared nodes</b>, equal positive roots meet. Select one to inspect each path and change its choice.</p>
    <h3>Move around</h3><p>Drag the diagram or use arrow keys when it has focus. Zoom with + and −, press F to fit, and use Tab then Enter or Space to activate a term. Undo a step with ⌘ Z or Ctrl Z.</p>
    <p>Depth counts substitutions along one path. A diagram holds up to 113 occurrences including parents. A deep path alone says nothing about record heights.</p>`);
}

function shelf(open){
  if(window.innerWidth>900)open=false;
  document.body.classList.toggle("browsing",open);
  $("shade").hidden=!open;
  $("browse").setAttribute("aria-expanded",String(open));
  document.querySelector("main").inert=open;
  document.querySelector(".mast").inert=open;
  $("shelf").inert=!open&&innerWidth<=900;
  if(open)$("hide").focus();
}
function dismissShelf(){
  if(!document.body.classList.contains("browsing"))return;
  shelf(false);
  $("browse").focus({preventScroll:true});
}
$("snapshot").onchange=ev=>setData(ev.target.value,true);
$("filter").onchange=()=>{
  const visible=listExamples();
  const match=matches[$("filter").value];
  if(visible.length&&!visible.some(e=>e.id===example))pick(visible[0].id);
  else if(!hub&&match&&!match(snapshot.rules[example][byPath("r").choice]))pick(example);
};
$("browse").onclick=()=>shelf(true);
$("hide").onclick=$("shade").onclick=dismissShelf;
$("undo").onclick=undo;
$("collapse").onclick=()=>change(()=>model.collapseAll(),"r");
$("reset").onclick=()=>{
  if(!hub){
    if(model.reset())history.push(path);
    path="r";mode="tree";reduced=false;render();
  }
};
$("reduce").onclick=()=>{reduced=!reduced;showIdentity(currentRoute())};
$("gcd").onclick=explainGcd;
$("choice").onclick=()=>choice(path);
$("help").onclick=help;
$("build").onclick=builder;
$("stats").onclick=stats;
$("scope").onclick=()=>construction?builder():stats();
$("totals").onclick=$("arithmetic").onclick=calculation;
$("shape").onclick=showShape;
$("close").onclick=()=>$("detail").close();
$("detail").addEventListener("click",ev=>{
  if(ev.target!==$("detail"))return;
  const r=ev.target.getBoundingClientRect();
  if(ev.clientX<r.left||ev.clientX>r.right||ev.clientY<r.top||ev.clientY>r.bottom)$("detail").close();
});
document.addEventListener("click",ev=>{
  const btn=ev.target.closest("button");
  if(!btn||btn.disabled||btn.closest("#graph"))return;
  const d=btn.dataset;
  if(btn.closest("#content")){
    if(d.options!==undefined)return choice(d.options);
    $("detail").close();
  }
  if(d.p)setData(d.p==="4"?quartic:`p${d.p}-small`);
  else if(d.demo){
    setData(`p${d.demo}-small`);
    pick(SplitModel.construct(+d.demo,1).root);
  }else if(d.example){dismissShelf();pick(d.example)}
  else if(d.mode){mode=d.mode;render()}
  else if(d.toggle)toggle(d.toggle);
  else if(d.trace){
    mode="tree";jump(hasChoice(byPath(d.trace))?d.trace:d.trace.slice(0,-1));
    diagram.focus(d.trace);
  }else if(d.jump)jump(d.jump);
  else if(d.choice!==undefined)change(()=>model.choose(d.addr,+d.choice),d.addr);
  else if(d.construct){dismissShelf();pick("",+d.construct)}
  else if(d.calculation!==undefined)calculation();
  else if(d.shape!==undefined)showShape();
  else if(btn.id==="openParent"){
    $("filter").value=partial()?"library":"all";listExamples();pick(hub.parent,0,model);
    $("examples").querySelector('[aria-current=true]')?.scrollIntoView({block:"nearest"});
  }else if(btn.id==="nextLevel"){
    change(()=>model.expandLevel(),"r");
  }else if(btn.id==="follow"){
    change(()=>model.follow(snapshot.deepest_path),child=>child.slice(0,-1));
    $("follow")?.focus({preventScroll:true});
  }
});
document.addEventListener("keydown",ev=>{
  if($("detail").open||$("catalog").hidden)return;
  if(document.body.classList.contains("browsing")){
    if(ev.key==="Escape")dismissShelf();
    return;
  }
  if((ev.metaKey||ev.ctrlKey)&&ev.key.toLowerCase()==="z"&&!hub){ev.preventDefault();undo()}
});
window.addEventListener("resize",()=>shelf(document.body.classList.contains("browsing")));
shelf(false);
setData("p4-20m");
