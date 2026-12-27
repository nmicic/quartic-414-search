// Separate from the bounded integer model: nodes are rational multiples
// of one of four unspecified positive roots, not values in snapshots.js.
"use strict";
(() => {
  const names=["e","x₁","x₂","x₃","x₄"];
  const colors=["#243961","#3854d1","#087c65","#aa4b18","#843c97"];
  const panel=$("families"), chart=$("symbolTree");
  let key="extended", family, branch=0, selected="r", undoStack=[], enlarged=false;
  const equation="e⁴ = x₁⁴ + x₂⁴ + x₃⁴ + x₄⁴";
  const count=()=>family.open.size+1;
  const leaves=s=>1+3*s;
  function expression(n){
    if(n.den===1n)return names[n.branch];
    const g=gcd(n.num,n.den);
    return fmt(n.num/g)+" × "+names[n.branch]+" / "+fmt(n.den/g);
  }
  function note(){
    const m=+$("extra").value;
    switch(key){
      case "original":return "Each of the four children splits once. The complete tree has 16 leaves at the same depth.";
      case "extended":return "Seven prime divisors give 16 + 4 + 4 + 64 leaves. All 117 node values differ, even before choosing where to stop.";
      case "lift":return "Extend one path below the 88 leaves. For this tree x₄ must be divisible by 51,659^"+(m+2)+".";
      case "single":return "A second ordering of the 9/7 seed gives every count 4 + 3m. Here x₃ must be divisible by 353^"+Math.max(2,m+1)+".";
    }
  }
  function setup(){
    family=Families.build(key,+$("extra").value);
    const {plan,counts}=family;
    undoStack=[];branch=0;selected="r";enlarged=false;
    $("extension").hidden=!plan.repeat;
    $("extraCount").value=$("extra").value;
    $("classNote").textContent=note();
    $("familyTitle").textContent="Fourth powers · "+leaves(counts.length-1)+"-leaf construction";
    for(const btn of $("plans").children)btn.setAttribute("aria-pressed",btn.dataset.plan===key);
    const peak=counts.reduce((x,y)=>x>y?x:y);
    $("spectrum").innerHTML=counts.map((n,s)=>{
      if(!s)return "";
      const label=leaves(s)+" leaves: "+fmt(n)+" decompositions";
      const last=counts.length-1,interval=last<10?1:Math.ceil(last/6);
      const tick=s===last||((s-1)%interval===0&&last-s>=Math.min(interval,2));
      return '<button data-size="'+s+'" title="'+label+'" aria-label="'+label+'"><i style="height:'+
        Math.max(3,Number(10000n*n/peak)/100)+'%"></i>'+(tick?'<small>'+leaves(s)+'</small>':'')+'</button>';
    }).join("");
    $("treeScroll").scrollTo(0,0);
    render();
  }
  function save(){
    undoStack.push({open:[...family.open],branch,selected});
    if(undoStack.length>100)undoStack.shift();
  }
  function previous(){
    if(!undoStack.length)return;
    const saved=undoStack.pop();
    family.open.clear();
    saved.open.forEach(path=>family.open.add(path));
    ({branch,selected}=saved);
    render();
  }
  function chooseSize(s){
    save();family.setSize(s);
    selected="r";branch=0;
    $("treeScroll").scrollTo(0,0);
    render();
  }
  function inspect(view){
    const n=view.node,expanded=!!view.children.length;
    selected=n.path;
    chart.querySelectorAll("[data-id]").forEach(el=>{
      el.setAttribute("aria-pressed",el.dataset.id===selected);
    });
    const fold=$("fold");
    fold.hidden=!n.row;
    const title=n.branch?"Branch "+n.branch+" · "+(expanded?view.leaves+" leaves":n.row?"collapsed":"leaf"):"Primitive top";
    $("focusName").textContent=title;
    $("focusExpr").textContent=n.branch?expression(n):view.leaves+" distinct positive fourth powers sum to e⁴.";
    $("focusRule").textContent=n.row?"Split identity: "+preview(n.row.p,n.row.roots,4):
      n.branch?"Contribution to the sum: ("+expression(n)+")⁴":note();
    if(n.row){
      fold.innerHTML=icon(expanded?"minus":"plus")+(expanded?"Collapse here":"Split here");
      fold.onclick=()=>{
        save();family.toggle(n);render();
      };
    }
  }
  function svg(tag,attrs,parent=chart){
    const el=document.createElementNS("http://www.w3.org/2000/svg",tag);
    for(const [k,v] of Object.entries(attrs))el.setAttribute(k,v);
    parent.append(el);
    return el;
  }
  function draw(view){
    const nodes=[], edges=[];
    const available=$("treeScroll").clientWidth;
    const width=enlarged?Math.max(available*1.35,view.leaves*26+160):available;
    // Keep room for the four branch labels even when most leaves
    // sit beneath one child. Descendants take equal space per leaf.
    let pitch=(width-12)/view.leaves;
    const spans=new Map();
    if(!branch){
      let space=width-12, remaining=view.leaves;
      for(const c of view.children.slice().sort((a,b)=>a.leaves-b.leaves)){
        pitch=space/remaining;
        const span=Math.max(Math.min(65,(width-12)/4),pitch*c.leaves);
        spans.set(c,span);space-=span;remaining-=c.leaves;
      }
    }
    let maxDepth=0;
    function layout(v,left,width,depth){
      v.x=left+width/2;v.y=30+depth*69;
      maxDepth=Math.max(maxDepth,depth);
      nodes.push(v);
      for(const child of v.children){
        const span=spans.get(child)??width*child.leaves/v.leaves;
        layout(child,left,span,depth+1);
        edges.push([v,child]);left+=span;
      }
      if(v.children.length&&v.node.depth>1)v.x=(v.children[0].x+v.children[3].x)/2;
    }
    layout(view,6,width-12,0);
    const height=72+maxDepth*69;
    chart.replaceChildren();
    chart.setAttribute("width",width);chart.setAttribute("height",height);
    chart.setAttribute("viewBox","0 0 "+width+" "+height);
    for(const [v,c] of edges){
      const mid=(c.y+v.y)/2;
      svg("path",{d:"M"+v.x+" "+v.y+" C"+v.x+" "+mid+" "+c.x+" "+mid+" "+c.x+" "+c.y,
        stroke:colors[c.node.branch],opacity:c.children.length?.78:.49,"stroke-width":c.children.length?1.9:1.35,fill:"none"});
    }
    for(const v of nodes){
      const n=v.node,color=colors[n.branch];
      const radius=n.row?Math.min(7,pitch*1.28):Math.min(4,Math.max(1,pitch*.32));
      const label=!n.branch?"e":n.depth===1?names[n.branch]+" · "+v.leaves:"";
      const text=expression(n)+(n.row?" · "+(v.children.length?"split by ":"can split by ")+fmt(n.row.p):"");
      const g=svg("g",{transform:"translate("+v.x+","+v.y+")",role:"button",tabindex:0,
        "data-id":n.path,"aria-label":text,style:"color:"+color});
      svg("title",{},g).textContent=text;
      svg("circle",{class:"ring",r:enlarged?12:radius+2},g);
      if(label){
        svg("rect",{x:-28,y:-13,width:56,height:26,rx:7,fill:color},g);
        svg("text",{y:4.5,"text-anchor":"middle",fill:"#fff"},g).textContent=label;
      }else{
        svg("circle",{r:radius,stroke:color,fill:n.row?"white":color,"stroke-width":n.row?1.7:.6},g);
        if(n.row&&radius>4)svg("path",{d:"M-3.5 0H3.5"+(v.children.length?"":"M0 -3.5V3.5"),stroke:color,"stroke-width":1.6},g);
      }
      if(label)svg("rect",{class:"labelRing",x:-31,y:-16,width:62,height:32,rx:9},g);
      g.onclick=()=>inspect(v);
      g.onkeydown=ev=>{
        if(ev.key==="Enter"||ev.key===" "){ev.preventDefault();inspect(v)}
      };
    }
    inspect(nodes.find(v=>v.node.path===selected)||view);
  }
  function render(){
    if(panel.hidden)return;
    const view=family.visible(),s=count(),n=leaves(s);
    const stat=(label,value)=>'<div><span>'+label+'</span><b>'+fmt(value)+'</b></div>';
    $("familyStats").innerHTML=stat("Tree leaves",n)+stat("Splits",s)+stat("Ways with "+n+" leaves",family.counts[s])+stat("Ways in this tree",family.total);
    const zoom=$("enlarge");
    zoom.title=enlarged?"Fit width":"Enlarge diagram";
    zoom.setAttribute("aria-label",zoom.title);
    zoom.setAttribute("aria-pressed",enlarged);
    zoom.innerHTML=icon(enlarged?"fit":"plus");
    for(const btn of $("spectrum").children)btn.setAttribute("aria-pressed",Number(btn.dataset.size)===s);
    const peak=family.counts.reduce((a,b,i,x)=>b>x[a]?i:a,1);
    $("spectrumText").textContent="4 to "+leaves(family.counts.length-1)+" leaves in steps of 3. "+
      (family.counts[peak]>1n?"Most choices: "+fmt(family.counts[peak])+" at "+leaves(peak)+" leaves.":"One way per leaf count.");
    $("familyUndo").disabled=!undoStack.length;
    $("familyCollapse").disabled=s===1;
    $("familyFull").disabled=s===family.counts.length-1;
    for(const [i,btn] of [...$("branches").children].entries()){
      btn.setAttribute("aria-pressed",branch===i);
      btn.textContent=i?names[i]+" · "+view.children[i-1].leaves:"All";
    }
    draw(branch?view.children[branch-1]:view);
  }
  function explain(){
    dialog("Distinct fourth powers",'<p class="math">'+equation+'</p><p>The x values are the absolute children of a primitive top from the signed 9/7 construction. A split replaces one term with four, preserving the sum and adding three leaves.</p>'+
      '<h3>Why different cuts give different sums of terms</h3><p>All node values in the specified tree are distinct. Stopping at different positions changes at least one summand. The total e⁴ stays fixed.</p>'+
      '<p>'+(key==="single"?"The other children are distinct units modulo 353. In the repeated branch each level has one fewer factor of 353 than the last. Siblings have different roots.":
        "For two positions, compare their squared values modulo a prime assigned to neither branch. A difference at one prime rules out equality even after removing signs."+(key==="lift"?" Added levels have fewer factors of 51,659 than the original fourth branch and more than the other branches.":""))+
      '</p><h3>Scope</h3><p>'+note()+' For each fixed construction the proof gives infinitely many primitive targets. A larger m may require a different target. The screen limit of 24 extra splits is not a mathematical bound.</p>');
  }
  function showCounts(){
    const {counts,total}=family;
    const line=(k,v)=>'<div class="detailRow"><span>'+k+'</span><b>'+v+'</b></div>';
    const ways=n=>n.children.length?1n+n.children.reduce((s,c)=>s*ways(c),1n):1n;
    dialog("Counting decompositions",'<p>Stop at a node, or split it and choose independently in all four children. A terminal node has one choice. The top must split.</p>'+
      '<div class="mathBlock">'+family.root.children.map(c=>fmt(ways(c))).join(" × ")+" = "+fmt(total)+'</div>'+
      '<p>For a specific number of leaves, group the choices by the number of splits. Each split adds three leaves: 1 + 3 × '+count()+' = '+leaves(count())+'. Different orders of performing the same splits count once.</p>'+
      '<h3>All stopping choices in this tree</h3>'+counts.map((n,i)=>i?line(leaves(i)+" leaves",fmt(n)):"").join(""));
  }
  function evidence(){
    const tree=family,{plan}=tree;
    const extra=+$("extra").value;
    const power=key==="single"?Math.max(2,extra+1):extra+2;
    const base=plan.repeat?"This progression forces divisibility by "+fmt(plan.repeat.p)+"²."+
      (power>2?" The displayed extension needs exponent "+power+"; the proof selects a finer index class.":""):"Each index gives the required prime divisors.";
    dialog("Modular certificate",'<p>Recurrence index n, not target e. The seed has e = 11,723,519. The signed child order is '+
      (key==="single"?"(−9,429,145; 6,325,290; −5,884,542; 9,511,740)":"(−9,429,145; 9,511,740; −5,884,542; 6,325,290)")+'.</p>'+
      '<div class="mathBlock">n = '+fmt(plan.start)+' + '+fmt(plan.stride)+' j, j ≥ 0</div><p>'+base+'</p>'+
      '<h3>Divisors and catalog identities</h3>'+plan.rows.map(r=>'<details><summary>'+names[r.branch]+': '+fmt(r.p)+' · return '+fmt(r.period)+' · hit '+fmt(r.hit)+'</summary><div class="mathBlock">'+preview(r.p,r.roots,4)+'</div></details>').join("")+
      '<h3>Finite checks</h3><p>The replay tests the base cycles, split identities and modular data. It does not expand the integer target or prove infinitely many lifts. See the accompanying proof for that argument.</p>'+
      '<button class="cta" id="replay">Replay checks</button><pre id="proofLog" role="status"></pre>');
    const button=$("replay"),log=$("proofLog");
    button.onclick=async()=>{
      button.disabled=true;log.textContent="Checking…";
      const lines=[];
      try{
        for(const line of Certificates.replay(tree)){
          if(!log.isConnected||!$("detail").open)return;
          lines.push(line);log.textContent=lines.join("\n");
          await new Promise(resolve=>setTimeout(resolve,10));
        }
        log.textContent="Finite checks passed.\n"+lines.join("\n");
      }catch(err){log.textContent="Failed: "+err.message}
      finally{button.disabled=false}
    };
  }
  for(const [id,p] of Object.entries(Families.plans)){
    const btn=document.createElement("button");
    btn.dataset.plan=id;btn.innerHTML="<span>"+p.name+"</span><b>"+p.size+"</b>";
    btn.onclick=()=>{key=id;setup()};
    $("plans").append(btn);
  }
  for(let i=0;i<5;i++){
    const btn=document.createElement("button");
    btn.onclick=()=>{
      branch=i;selected=i?"r"+i:"r";$("treeScroll").scrollTo(0,0);render();
    };
    $("branches").append(btn);
  }
  $("spectrum").onclick=ev=>{
    const btn=ev.target.closest("[data-size]");
    if(btn)chooseSize(+btn.dataset.size);
  };
  $("extra").oninput=setup;
  $("familyFull").onclick=()=>chooseSize(family.counts.length-1);
  $("enlarge").onclick=()=>{
    enlarged=!enlarged;
    render();
    const mark=chart.querySelector('[aria-pressed="true"]');
    const scroll=$("treeScroll");
    scroll.scrollLeft=mark.getBoundingClientRect().left-scroll.getBoundingClientRect().left+scroll.scrollLeft-scroll.clientWidth/2;
  };
  $("familyCollapse").onclick=()=>chooseSize(1);
  $("familyUndo").onclick=previous;
  $("why").onclick=explain;
  $("countMath").onclick=showCounts;
  $("evidence").onclick=evidence;
  function switchView(){
    const active=location.hash==="#families";
    dismissShelf();
    if($("detail").open)$("detail").close();
    panel.hidden=!active;
    $("catalog").hidden=active;
    document.querySelector(".settings").hidden=active;
    document.body.classList.toggle("symbolic",active);
    for(const a of document.querySelectorAll(".books a")){
      if(a.hash===(active?"#families":"#catalog"))a.setAttribute("aria-current","page");
      else a.removeAttribute("aria-current");
    }
    $("help").onclick=active?explain:help;
    if(active)family?render():setup();
    window.scrollTo(0,0);
  }
  window.addEventListener("hashchange",switchView);
  window.addEventListener("resize",render);
  document.addEventListener("keydown",ev=>{
    if(!panel.hidden&&!$("detail").open&&(ev.metaKey||ev.ctrlKey)&&ev.key.toLowerCase()==="z"){
      ev.preventDefault();previous();
    }
  });
  switchView();
})();
