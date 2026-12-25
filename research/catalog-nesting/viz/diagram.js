
"use strict";

// Geometry uses CSS pixels. Root labels and multiplicities come from the exact tree.
function createDiagram(activate) {
  const box=document.getElementById("viewport"), graph=document.getElementById("graph");
  let scene, width=0, height=0, scale=1, dx=0, dy=0, auto=true;
  const pointers=new Map();
  let dragged=false, lastPinch=0;
  const clamp=(n,min,max)=>Math.max(min,Math.min(max,n));
  function project() {
    const w=box.clientWidth, h=box.clientHeight;
    const clampAxis=(v,a,b)=>a>b?clamp(v,b-a-10,10):(b-a)/2;
    dx=clampAxis(dx,width*scale,w);
    dy=clampAxis(dy,height*scale,h);
    graph.style.transform=`translate(${dx}px,${dy}px) scale(${scale})`;
    document.getElementById("percent").textContent=Math.round(scale*100)+"%";
    document.getElementById("zoomIn").disabled=scale>=2.5;
    document.getElementById("zoomOut").disabled=scale<=.03;
    box.style.touchAction=height*scale>h+1?"none":"pan-y";
  }
  function fit() {
    auto=true;
    scale=Math.min(1,box.clientWidth/width,box.clientHeight/height);
    dx=dy=0;
    project();
  }
  function zoom(s,x=box.clientWidth/2,y=box.clientHeight/2) {
    auto=false;
    const old=scale;
    scale=clamp(s,.03,2.5);
    dx=x-(x-dx)*scale/old;
    dy=y-(y-dy)*scale/old;
    project();
  }
  function pan(x,y) { dx+=x;dy+=y;project(); }
  function reveal(el) {
    if(!el)return;
    const a=el.getBoundingClientRect(),b=box.getBoundingClientRect();
    const shift=(x,y,l,r)=>x<l+8?l+8-x:y>r-8?r-8-y:0;
    pan(shift(a.left,a.right,b.left,b.right),shift(a.top,a.bottom,b.top,b.bottom));
  }
  document.getElementById("zoomOut").onclick=()=>zoom(scale/1.22);
  document.getElementById("zoomIn").onclick=()=>zoom(scale*1.22);
  document.getElementById("fit").onclick=fit;
  document.getElementById("percent").onclick=()=>zoom(1);
  box.addEventListener("keydown",ev=>{
    if(ev.metaKey||ev.altKey||ev.ctrlKey)return;
    const moves={ArrowLeft:[50,0],ArrowRight:[-50,0],ArrowUp:[0,50],ArrowDown:[0,-50]};
    if(moves[ev.key]) pan(...moves[ev.key]);
    else if(ev.key==="+"||ev.key==="=")zoom(scale*1.22);
    else if(ev.key==="-")zoom(scale/1.22);
    else if(ev.key.toLowerCase()==="f")fit();
    else return;
    ev.preventDefault();
  });
  box.addEventListener("wheel",ev=>{
    if(ev.ctrlKey||ev.metaKey){
      const b=box.getBoundingClientRect();
      ev.preventDefault();
      zoom(scale*Math.exp(-ev.deltaY*.008),ev.clientX-b.left,ev.clientY-b.top);
    } else if(width*scale>box.clientWidth+1||height*scale>box.clientHeight+1) {
      const [x,y]=[dx,dy];
      pan(-ev.deltaX,-ev.deltaY);
      if(x!==dx||y!==dy)ev.preventDefault();
    }
  },{passive:false});
  box.addEventListener("pointerdown",ev=>{
    if(ev.button!==0)return;
    if(!pointers.size)dragged=false;
    pointers.set(ev.pointerId,[ev.clientX,ev.clientY]);
    if(pointers.size===2) {
      const [a,b]=[...pointers.values()];
      lastPinch=Math.hypot(a[0]-b[0],a[1]-b[1]);
    }
  });
  box.addEventListener("pointermove",ev=>{
    const point=pointers.get(ev.pointerId);
    if(!point)return;
    const x=ev.clientX-point[0], y=ev.clientY-point[1];
    if(!dragged&&Math.hypot(x,y)<5&&pointers.size===1)return;
    dragged=true;
    box.classList.add("dragging");
    if(!box.hasPointerCapture(ev.pointerId))box.setPointerCapture(ev.pointerId);
    pointers.set(ev.pointerId,[ev.clientX,ev.clientY]);
    if(pointers.size===2){
      const [a,b]=[...pointers.values()], rect=box.getBoundingClientRect();
      const pinch=Math.hypot(a[0]-b[0],a[1]-b[1]);
      if(lastPinch>0)zoom(scale*pinch/lastPinch,(a[0]+b[0])/2-rect.left,(a[1]+b[1])/2-rect.top);
      lastPinch=pinch;
    } else pan(x,y);
  });
  function drop(ev) {
    pointers.delete(ev.pointerId);
    if(!pointers.size)box.classList.remove("dragging");
  }
  for(const name of ["pointerup","pointercancel"])window.addEventListener(name,drop);
  graph.addEventListener("click",ev=>{
    if(dragged&&ev.detail)return;
    const btn=ev.target.closest("button");
    if(btn)activate(btn);
  });
  graph.addEventListener("focusin",ev=>{box.scrollLeft=box.scrollTop=0;reveal(ev.target)});
  // Equal positive values can merge. Zero is still a separate term each time.
  function collect() {
    const {tree,shared,hub}=scene;
    if(hub) {
      const nodes=hub.parents.map(parent=>({id:"p"+parent,root:parent,parent,layer:0,paths:[]}));
      const center={id:"target",root:hub.child,layer:1,paths:[]};
      const links=nodes.map(from=>({from,to:center,hot:from.parent===hub.parent}));
      return {nodes:[...nodes,center],links};
    }
    const byId=new Map(), byPath=new Map(), edges=new Map(), choices=new Map();
    if(shared)for(const n of tree.nodes)if(n.expanded){
      if(!choices.has(n.root))choices.set(n.root,new Set());
      choices.get(n.root).add(n.choice);
    }
    function connect(from,to){
      const tag=from.id+"-"+to.id;
      if(!edges.has(tag)){
        edges.set(tag,{from,to,mult:0});
        from.children.push(to);
      }
      edges.get(tag).mult++;
    }
    for(const n of tree.nodes) {
      const key=shared&&n.root!=="0"?"v"+n.root:n.path;
      if(!byId.has(key))byId.set(key,{id:key,root:n.root,paths:[],layer:0,children:[],expanded:0});
      const v=byId.get(key);
      v.paths.push(n.path);
      if(n.expanded)v.expanded++;
      if(n.path!=="r")connect(byPath.get(n.path.slice(0,-1)),v);
      // When copies use different tuples, give each tuple a separate junction.
      // Selecting one shows exactly the paths that chose that whole equation.
      if(n.expanded&&choices.get(n.root)?.size>1){
        const id=key+"c"+n.choice;
        if(!byId.has(id))byId.set(id,{id,root:n.root,option:n.choice+1,paths:[],children:[],layer:0});
        const branch=byId.get(id);
        branch.paths.push(n.path);
        connect(v,branch);
        byPath.set(n.path,branch);
      }else{
        byPath.set(n.path,v);
      }
    }
    const nodes=[...byId.values()];
    // Decreasing roots give a topological order, even after merging across levels.
    for(const u of nodes.slice().sort((a,b)=>BigInt(a.root)>BigInt(b.root)?-1:BigInt(a.root)<BigInt(b.root)?1:(a.option||0)-(b.option||0)))
      for(const v of u.children)v.layer=Math.max(v.layer,u.layer+1);
    return {nodes,links:[...edges.values()]};
  }
  function layout() {
    if(!scene)return;
    const {model,selected,route,hub,shared}=scene;
    const w=box.clientWidth, mobile=w<545;
    if(!w)return;
    const {nodes,links}=collect();
    const levels=[];
    for(const n of nodes) {
      (levels[n.layer]??=[]).push(n);
      n.can=!hub&&!n.option&&model.options(n.root).length>0;
      n.top=hub?n.id==="target":n.paths.includes("r");
      n.current=hub?n.parent===hub.parent:n.paths.includes(selected);
      n.route=!hub&&n.paths.some(path=>route.includes(path));
      const extra=(n.can?32:0)+(n.paths.length>1?39:0);
      n.w=n.option?94+extra:Math.max(mobile?88:shared?90:106,Math.ceil(fmt(n.root).length*(mobile?9.6:11)+(shared?35:43)+extra));
      n.h=mobile?37:46;
    }
    const maxRow=Math.max(...levels.map(row=>row.length));
    const outline=mobile&&!shared&&!hub;
    const columns=!mobile&&!shared&&!hub&&maxRow>=8&&levels.length<=4;
    const sideways=!outline&&!columns&&(hub||maxRow>=8&&!(shared&&maxRow<=10&&w>=820)||mobile&&levels.length<=3);
    const dense=columns||(!sideways&&!outline&&levels.length>=5)||(sideways&&maxRow>=8);
    if(dense)for(const v of nodes)v.h=37;
    const stack=sideways?maxRow*(mobile?46:51)+12:outline?nodes.length*45+18:
      columns?290:(levels.length-1)*(dense?57:77)+68;
    const budget=mobile?430:clamp(innerHeight-425,282,640);
    box.style.minHeight=Math.min(budget,Math.max(mobile?227:218,stack))+"px";
    const h=box.clientHeight;
    let direction;
    if(outline){
      direction="outline";
      const indent=clamp((w-171)/levels.length,16,43),sep=clamp((h-58)/Math.max(1,nodes.length-1),45,60);
      let widest=0;
      nodes.forEach((v,i)=>{
        v.x=12+indent*v.layer+v.w/2;
        v.y=29+sep*i;
        widest=Math.max(widest,v.x+v.w/2);
      });
      width=widest+12;height=nodes.at(-1).y+29;
    } else if(columns) {
      // Keep all four sets of siblings in view without a 16-row stack.
      direction="columns";
      const branches=levels[1].map(parent=>nodes.filter(n=>n.paths[0].startsWith(parent.id)));
      const pitch=Math.max(...branches.map(row=>row.length));
      const span=Math.max(...nodes.map(n=>n.w+32*Math.max(0,n.layer-1)))+18;
      const gap=clamp((h-120)/Math.max(1,pitch-1),44,64);
      width=Math.max(span*4,Math.min(w-6,1060));height=120+(pitch-1)*gap;
      nodes[0].x=width/2;nodes[0].y=28;
      branches.forEach((row,i)=>row.forEach((v,j)=>{
        v.x=width*(i+.5)/4-14+32*(v.layer-1)+(v.w-row[0].w)/2;
        v.y=91+j*gap;
      }));
    } else if(sideways) {
      direction="side";
      const sizes=levels.map(row=>Math.max(...row.map(v=>v.w)));
      const gap=clamp((w-sizes.reduce((a,b)=>a+b,0)-30)/Math.max(1,levels.length-1),mobile?28:45,hub?330:190);
      const space=clamp((h-12)/maxRow,dense?44:mobile?45:53,hub?78:85);
      let x=10;
      height=space*maxRow+12;
      levels.forEach((row,i)=>{
        const pitch=Math.min(space*maxRow/row.length,space*2.35);
        row.forEach((v,j)=>{v.x=x+sizes[i]/2;v.y=height/2+(j-(row.length-1)/2)*pitch});
        x+=sizes[i]+gap;
      });
      width=x-gap+10;
    } else {
      direction="down";
      const avail=Math.min(w-32,maxRow*clamp(w/4.7,155,248));
      const span=row=>row.reduce((t,v)=>t+v.w,0)+Math.max(row.length-1,0)*15;
      width=Math.max(avail,...levels.map(span))+24;
      const interval=clamp((h*Math.max(1,width/w)-84)/Math.max(1,levels.length-1),dense?57:77,levels.length===2?164:145);
      height=80+(levels.length-1)*interval;
      levels.forEach((row,i)=>{
        let x=12;
        const pad=(width-24-row.reduce((t,v)=>t+v.w,0))/row.length;
        row.forEach(v=>{
          v.x=x+(v.w+pad)/2;
          v.y=40+i*interval;
          x+=v.w+pad;
        });
      });
    }
    const wires=links.map(({from:a,to:b,hot,mult})=>{
      const active=a.route&&b.route;
      let d;
      if(direction==="down"||direction==="columns"&&!a.layer){
        const y=a.y+a.h/2,t=b.y-b.h/2,m=(y+t)/2;
        d=`M${a.x} ${y} C${a.x} ${m+5} ${b.x} ${m-5} ${b.x} ${t}`;
      }else if(direction==="side"){
        const x=a.x+a.w/2,t=b.x-b.w/2,m=(x+t)/2;
        d=`M${x} ${a.y} C${m} ${a.y} ${m} ${b.y} ${t} ${b.y}`;
      }else{
        const x=a.x-a.w/2+15,t=b.x-b.w/2;
        d=`M${x} ${a.y} V${b.y-8} Q${x} ${b.y} ${Math.max(x,t-1)} ${b.y} H${t}`;
      }
      const cls=active?"route":hot||b.can||b.current?"hot":"";
      return `<path d="${d}" data-from="${a.id}" data-to="${b.id}" class="${cls}" ${hub?'marker-end="url(#arrow)"':""}>${mult>1?`<title>${mult} occurrences</title>`:""}</path>`;
    });
    const arrow=hub?'<defs><marker id="arrow" markerWidth="8" markerHeight="8" refX="8" refY="4" orient="auto" markerUnits="userSpaceOnUse"><path d="M0 0L8 4L0 8Z" style="fill:#637ce2;stroke:none"/></marker></defs>':"";
    const focused=graph.contains(document.activeElement)?document.activeElement?.dataset.path:null;
    graph.style.width=width+"px";graph.style.height=height+"px";
    graph.innerHTML=`<svg aria-hidden="true" width="${width}" height="${height}" class="wires">${arrow}${wires.join("")}</svg>`+
      nodes.map(n=>{
        const count=n.paths.length;
        const grouped=count>1;
        const name=hub?(n.parent?"Select parent":"Sample of parents for"):
          n.option?`Inspect choice ${n.option} for`:grouped?`Inspect ${count} occurrences of`:n.can&&!shared?n.expanded?"Collapse":"Expand":"Inspect";
        const title=`${name} ${term(n.root,model.p)}`;
        if(n.option)return `<button class="node junction" data-key="${n.id}" data-option="${n.option}" data-paths="${n.paths.join(" ")}"
          style="left:${n.x-n.w/2}px;top:${n.y-n.h/2}px;width:${n.w}px;height:${n.h}px"
          aria-label="${title}" title="${title}">Choice ${n.option}${grouped?" ×"+count:""}</button>`;
        const attrs=hub?n.parent?`data-parent="${n.parent}"`:"data-hub":
          `data-path="${n.paths[0]}" data-paths="${n.paths.join(" ")}" data-count="${count}" ${n.can&&!grouped?`aria-expanded="${!!n.expanded}"`:""}`;
        return `<button type="button" class="node${n.can?" active":""}${n.top?" top":""}${n.current?" selected":""}${n.route?" route":""}" data-key="${n.id}" data-root="${n.root}" ${attrs}
          style="left:${n.x-n.w/2}px;top:${n.y-n.h/2}px;width:${n.w}px;height:${n.h}px;font-size:${mobile?18:21}px"
          aria-label="${title}" title="${title}">
          <span class="slot">${term(n.root,model.p)}</span>${grouped?`<span class="mult">×${count}</span>`:""}${n.can?`<span class="circle">${icon(shared?"more":n.expanded?"minus":"plus")}</span>`:""}</button>`;
      }).join("");
    if(auto)fit();else project();
    if(focused)graph.querySelector(`[data-path="${focused}"]`)?.focus({preventScroll:true});
  }
  function illuminate(ev) {
    const target=ev.target.closest?.(".node");
    for(const path of graph.querySelectorAll(".wires [data-from]")){
      const key=target?.dataset.key;
      path.classList.toggle("lit",!!key&&(path.dataset.to===key||path.dataset.from===key));
    }
  }
  graph.addEventListener("pointerover",illuminate);
  graph.addEventListener("pointerout",()=>graph.querySelectorAll(".lit").forEach(el=>el.classList.remove("lit")));
  new ResizeObserver(()=>{if(scene&&box.clientWidth!==scene.lastWidth){scene.lastWidth=box.clientWidth;layout()}else if(auto&&width)fit()}).observe(box);
  window.addEventListener("resize",layout);
  return {
    render(next,reset=true){
      scene=next;scene.lastWidth=box.clientWidth;
      if(reset)auto=true;
      layout();
      if(auto&&scale<.62){
        zoom(.74);
        reveal(graph.querySelector(".node.selected")||graph.querySelector(".node.top"));
      }
    },
    focus(path){
      const button=graph.querySelector(`[data-paths~="${path}"]`);
      if(button){button.focus({preventScroll:true});reveal(button)}
    }
  };
}
