"use strict";
// node test-model.cjs — uses the same offline scripts as index.html.
const assert = require("node:assert/strict");
global.window = global;
require("./snapshots.js");
require("./model.js");
const {SplitModel, SNAPSHOTS} = global;
const quartic = SNAPSHOTS["p4-14m"], squares = SNAPSHOTS["p2-small"];
const example = root => new SplitModel(quartic, String(root));
const sum = (roots, p) => roots.reduce((s,x) => s + BigInt(x)**BigInt(p), 0n);
const values = tree => tree.leaves.map(n => n.root);
let states = 0, choices = 0;

{
  const m = new SplitModel(SNAPSHOTS["p4-16m"],"14314293");
  const s = m.shape("r");
  assert.equal(s.delta,475425551n);
  assert.equal(s.squares,0);
  assert.equal(s.fixed,false);
  assert.equal(sum(s.product,2),4n*14314293n**4n);
  const scaled=example(1412);
  assert.deepEqual(scaled.shape("r",true),example(353).shape("r"));
  assert.deepEqual(scaled.shape("r").ray,scaled.shape("r",true).ray);
  assert.deepEqual(scaled.shape("r",true).product,[9941n,186709n,40541n,159709n]);
  const equal=new SplitModel(squares,"2").shape("r");
  assert.equal(equal.fixed,true);
  assert.equal(equal.ray,null);
  assert.equal(new SplitModel(SNAPSHOTS["p3-small"],"7").shape("r"),null);
}

// Independently account for visible occurrences, without deduplicating roots.
function check(model) {
  const tree = model.tree();
  const {nodes, leaves, depth, original} = tree;
  assert(nodes.length <= 113);
  assert.equal(original, BigInt(model.root)**BigInt(model.p));
  assert.equal(tree.sum, original);
  assert.equal(sum(values(tree), model.p), original);
  assert.equal(depth, Math.max(...nodes.map(n => n.depth)));
  const splits = nodes.filter(n => n.expanded).length;
  assert.equal(nodes.length, 1 + 4*splits);
  assert.equal(leaves.length, 1 + 3*splits);
  let next = 0, term = 0;
  function visit(path, root) {
    const node = nodes[next++];
    assert.equal(node.path, path);
    assert.equal(node.root, root);
    assert.match(node.root, /^(0|[1-9]\d*)$/);
    assert.equal(node.depth, path.length-1);
    if (!node.expanded) {
      assert.deepEqual(node.children, []);
      assert.equal(node, leaves[term++]);
      return;
    }
    const tuple = model.options(root)[node.choice];
    assert.deepEqual(node.children, tuple.map((_,i) => path+i));
    tuple.forEach((value,i) => visit(path+i, value));
  }
  visit("r", model.root);
  assert.equal(next, nodes.length);
  assert.equal(term, leaves.length);
  states++;
  return tree;
}

for (const snapshot of Object.values(SNAPSHOTS)) {
  for (const [top, options] of Object.entries(snapshot.rules)) {
    const model = new SplitModel(snapshot, top);
    assert.equal(model.p, snapshot.p);
    assert(!model.canUndo);
    assert.deepEqual(model.options(top), options.map(tuple => tuple.map(String)));
    options.forEach((tuple,i) => {
      model.choose("r", i);
      assert.deepEqual(values(check(model)), tuple.map(String));
      const id = model.identity("r");
      assert.equal(id.root, top);
      assert.deepEqual(id.roots, tuple.map(String));
      assert.equal(BigInt(id.reducedRoot)*BigInt(id.gcd), BigInt(top));
      assert.deepEqual(id.reducedRoots.map(x => String(BigInt(x)*BigInt(id.gcd))), id.roots);
      assert.equal(sum(id.reducedRoots, model.p), BigInt(id.reducedRoot)**BigInt(model.p));
      choices++;
    });
  }
}

{
  const m = example("005463");
  assert.equal(m.root, "5463");
  const start = check(m);
  assert.deepEqual(values(start), ["410","1412","3910","5055"]);
  assert.equal(m.identity("r0"), null);
  assert(!m.toggle("r0") && !m.undo());
  assert.deepEqual(m.identity("r1"), {
    root:"1412", roots:["120","480","1088","1260"], gcd:"4",
    reducedRoot:"353", reducedRoots:["30","120","272","315"]
  });
  assert(m.toggle("r1"));
  const nested = check(m);
  assert.equal(nested.depth, 2);
  assert.deepEqual(values(nested), ["410","120","480","1088","1260","3910","5055"]);
  assert(!m.choose("r",0) && !m.expandLevel());
  assert.deepEqual(check(m), nested);
  assert(m.collapseAll());
  assert.deepEqual(values(check(m)), ["5463"]);
  assert(m.reset());
  assert.deepEqual(check(m), start);
  assert(m.undo() && check(m).depth === 0);
  assert(m.undo());
  assert.deepEqual(check(m), nested);
  assert(m.undo() && !m.canUndo);
  assert.deepEqual(check(m), start);
}

{
  const m = example(5640243);
  for (const [i,factor] of ["3","1","49","7","427"].entries()) {
    m.choose("r", i);
    assert.equal(m.identity("r").gcd, factor);
    check(m);
  }
  m.collapseAll();
  assert.equal(check(m).nodes[0].choice, 4);
  assert.equal(m.identity("r").gcd, "427");
  m.toggle("r");
  assert.deepEqual(values(check(m)), m.options(m.root)[4]);
  m.reset();
  assert.equal(check(m).nodes[0].choice, 0);
  assert.equal(example(31127).options("31127").length, 2);
  assert.equal(values(check(example(325193))).filter(x => x==="244580").length, 2);
  assert.equal(values(check(example(422481)))[0], "0");
  assert.equal(example(12197457).options(12197457).length, 2);
  assert.deepEqual(new SplitModel(SNAPSHOTS["p4-12m"],"353").options(12197457), []);
  const isolated = example(241651);
  assert(!isolated.expandLevel());
  assert.equal(check(isolated).depth, 1);
  const hub = example(142800);
  assert.equal(check(hub).depth, 0);
  assert(!hub.toggle("r") && !hub.canUndo);
}

{
  // Two equal children can have different, independently expandable choices.
  const m = new SplitModel(squares,"9");
  m.choose("r",1);
  assert.deepEqual(values(check(m)), ["0","3","6","6"]);
  m.choose("r2",1);
  m.choose("r3",2);
  m.toggle("r23");
  const before = check(m);
  m.choose("r2",0);
  const after = check(m);
  assert(!after.nodes.some(n => n.path.length > 3 && n.path.startsWith("r2")));
  const sibling = tree => tree.nodes.filter(n => n.path.startsWith("r3"));
  assert.deepEqual(sibling(after), sibling(before));
  m.undo();
  assert.deepEqual(check(m), before);
  m.toggle("r2");
  assert.equal(m.identity("r2").roots, m.options("6")[1]);
  m.choose("r2",1);
  assert.equal(check(m).depth, 2);
  const zeros = new SplitModel(squares,"5");
  assert.deepEqual(values(check(zeros)), ["0","0","3","4"]);
}

{
  const route = quartic.deepest_path;
  const m = example(route[0]);
  for (let depth = 2; depth < route.length; depth++) {
    const path = m.follow(route);
    const tree = check(m);
    assert.equal(tree.depth, depth);
    assert.equal(tree.leaves.length, 1 + 3*depth);
    assert.equal(tree.nodes.find(n => n.path === path).root, String(route[depth]));
  }
  assert.equal(m.follow(route), null);
  assert.equal(check(m).depth, 6);
  assert(m.undo());
  assert.equal(check(m).depth, 5);
  const other = new SplitModel(squares, "5");
  assert.equal(other.follow(["5","2","1"]), "r1");
  assert.equal(check(other).nodes[0].choice, 1);
  assert.equal(other.follow(["5","2","1"]), "r10");
  assert.equal(other.follow(["5","2","1"]), null);
  assert.equal(check(other).leaves.length, 7);
}

for (const p of [2,3,4,5]) for (const k of [1,2,3]) {
  const snapshot = SplitModel.construct(p,k);
  const m = new SplitModel(snapshot,snapshot.root);
  assert.equal(m.root, String([0n,0n,2n,7n,353n,144n][p]**BigInt(k)));
  assert.equal(check(m).depth, 1);
  for (let i=2; i<=k; i++) {
    const before = check(m);
    assert(m.expandLevel());
    const expanded = check(m);
    assert.equal(expanded.depth,i);
    assert.equal(expanded.leaves.length,4**i);
    assert(m.undo());
    assert.deepEqual(check(m),before);
    m.expandLevel();
  }
  assert(!m.expandLevel());
  if (k===3) assert.equal(check(m).nodes.length,85);
  if (p===4 && k===2) {
    const real = example(124609);
    real.expandLevel();
    assert.deepEqual(check(real), check(m));
    assert.equal(new Set(values(check(real))).size,10);
  }
}

{
  // An over-limit batch or single change leaves both state and undo intact.
  const m = new SplitModel(squares,"16");
  m.expandLevel();
  const prior = check(m);
  m.expandLevel();
  const full = check(m);
  assert.equal(full.nodes.length,85);
  assert.throws(() => m.expandLevel(), /113/);
  assert.deepEqual(check(m),full);
  assert(m.undo());
  assert.deepEqual(check(m),prior);
  for (const snapshot of [squares,SNAPSHOTS["p3-small"]]) {
    const chain = snapshot.deepest_path;
    const deep = new SplitModel(snapshot,String(chain[0]));
    while (deep.follow(chain)) check(deep);
    const last = check(deep);
    assert.equal(last.depth, chain.length-1);
    if (snapshot.p===3) {
      assert.equal(last.nodes.length,113);
      const folded=last.leaves.find(n=>deep.options(n.root).length);
      assert.throws(() => deep.toggle(folded.path), /113/);
      assert.deepEqual(check(deep),last);
    }
  }
}

{
  const scale = 9007199254740993n;
  const top = String(scale*353n);
  const tuple = [30n,120n,272n,315n].map(x => String(x*scale));
  const big = new SplitModel({p:4, rules:{[top]:[tuple]}},top);
  assert.equal(big.identity("r").gcd,String(scale));
  assert.equal(check(big).sum,scale**4n*353n**4n);
  assert.throws(() => big.choose("r",1), RangeError);
  assert.throws(() => big.toggle("r00"), RangeError);
  assert(!big.canUndo);
  assert.throws(() => new SplitModel(quartic,Number.MAX_SAFE_INTEGER+1));
  assert.throws(() => SplitModel.construct(4,4), RangeError);
  for (const tuple of [[0,0,0,353],[30,120,315,272],[30,120,272,316],[1,2,3],[-1,0,1,2]]) {
    assert.throws(() => new SplitModel({p:4,rules:{353:[tuple]}},"353"));
  }
}

console.log(`SplitModel passed: ${choices} bundled choices, ${states} checked states, 12 constructions.`);
