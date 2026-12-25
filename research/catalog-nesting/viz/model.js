// Classic script. Paths address occurrences, including equal siblings.
(() => {
  "use strict";
  // Room for the longest supplied path (28 steps), including its siblings.
  const MAX_NODES = 1 + 4 * 28;
  const EMPTY = Object.freeze([]);
  const SEEDS = {
    2: [2n, [1n, 1n, 1n, 1n]],
    3: [7n, [1n, 1n, 5n, 6n]],
    4: [353n, [30n, 120n, 272n, 315n]],
    5: [144n, [27n, 84n, 110n, 133n]]
  };

  function decimal(value) {
    if ((typeof value === "number" && Number.isSafeInteger(value) && value >= 0) ||
        (typeof value === "bigint" && value >= 0n)) return String(value);
    if (typeof value === "string" && /^\d+$/.test(value)) return String(BigInt(value));
    throw new TypeError("Use a nonnegative integer root, with large roots written as decimal strings.");
  }

  function gcd(a, b) {
    while (b) [a, b] = [b, a % b];
    return a;
  }

  function checkedRules(snapshot) {
    const rules = new Map(), p = BigInt(snapshot.p);
    for (const [top, options] of Object.entries(snapshot.rules)) {
      if (decimal(top) !== top || !Array.isArray(options) || !options.length)
        throw new Error(`Invalid split list at ${top}.`);
      const seen = new Set();
      const tuples = options.map(option => {
        if (!Array.isArray(option) || option.length !== 4)
          throw new Error(`Each split of ${top} needs four roots.`);
        const tuple = option.map(decimal);
        const values = tuple.map(BigInt);
        if (values[3] >= BigInt(top) || values.some((x,i) => i && x < values[i-1]) ||
            values.reduce((sum,x) => sum + x**p, 0n) !== BigInt(top)**p)
          throw new Error(`Invalid split of ${top} for exponent ${p}.`);
        const key = tuple.join(",");
        if (seen.has(key)) throw new Error(`Duplicate split of ${top}.`);
        seen.add(key);
        return Object.freeze(tuple);
      });
      rules.set(top, Object.freeze(tuples));
    }
    return rules;
  }

  class SplitModel {
    #rules;
    #state;
    #firstChoice;
    #history = [];

    constructor(snapshot, rootString, firstChoice=0) {
      if (!Number.isSafeInteger(snapshot.p) || snapshot.p < 2)
        throw new TypeError("The exponent must be an integer of at least two.");
      this.p = snapshot.p;
      this.root = decimal(rootString);
      this.#rules = checkedRules(snapshot);
      if (firstChoice !== 0 && (!Number.isInteger(firstChoice) || !this.options(this.root)[firstChoice]))
        throw new RangeError("Missing starting equation.");
      this.#firstChoice = firstChoice;
      this.#state = this.#initial();
    }

    static construct(p, k) {
      if (!Number.isInteger(p) || !SEEDS[p] || !Number.isInteger(k) || k < 1 || k > 3)
        throw new RangeError("Choose p from 2 through 5 and a construction depth from 1 through 3.");
      const [base, terms] = SEEDS[p];
      const top = base ** BigInt(k);
      const rules = {};
      function build(d, remaining) {
        if (!remaining || rules[d]) return;
        const children = terms.map(x => x * (d / base));
        rules[d] = [children.map(String)];
        for (const child of children) build(child, remaining - 1);
      }
      build(top, k);
      return {p, root: String(top), rules};
    }

    options(root) {
      return this.#rules.get(decimal(root)) || EMPTY;
    }

    #initial() {
      const state = new Map();
      if (this.options(this.root).length) state.set("r", {expanded:true, choice:this.#firstChoice});
      return state;
    }

    tree() {
      const nodes = [], leaves = [];
      const p = BigInt(this.p), original = BigInt(this.root)**p;
      let sum = 0n, depth = 0;
      const visit = (path, root) => {
        const {expanded, choice} = this.#state.get(path) || {expanded:false, choice:0};
        const node = {path, root, depth:path.length - 1, expanded, choice, children:[]};
        nodes.push(node);
        depth = Math.max(depth, node.depth);
        if (!expanded) {
          leaves.push(node);
          sum += BigInt(root)**p;
          return;
        }
        this.options(root)[choice].forEach((child, i) => {
          node.children.push(path + i);
          visit(path + i, child);
        });
      };
      visit("r", this.root);
      if (sum !== original) throw new Error("The displayed leaves do not sum to the original power.");
      return {nodes, leaves, depth, sum, original};
    }

    #node(path) {
      const node = this.tree().nodes.find(n => n.path === path);
      if (!node) throw new RangeError(`No visible occurrence at ${path}.`);
      return node;
    }

    identity(path) {
      const {root, choice} = this.#node(path);
      const roots = this.options(root)[choice];
      if (!roots) return null;
      const factor = roots.map(BigInt).reduce(gcd, BigInt(root));
      const reduce = x => String(BigInt(x) / factor);
      return {root, roots, gcd:String(factor), reducedRoot:reduce(root), reducedRoots:roots.map(reduce)};
    }

    // Scalar first, descending coordinates, as in the four-square shape notes.
    shape(path, reduced=false) {
      if (this.p!==2 && this.p!==4) return null;
      const id=this.identity(path);
      const e=BigInt(reduced?id.reducedRoot:id.root);
      const roots=(reduced?id.reducedRoots:id.roots).map(BigInt).reverse();
      const q=roots.map(r=>this.p===4?r*r:r);
      const [x,y,z,w]=q;
      const product=[x-y-z-w,x+y+z-w,x-y+z+w,x+y-z+w];
      const abs=v=>v<0n?-v:v;
      const image=product.map(abs).sort((a,b)=>a>b?-1:a<b?1:0);
      const norm=t=>t.reduce((s,v)=>s+v*v,0n);
      const n=norm(q);
      const fixed=image.every((v,i)=>v===2n*q[i]);
      if (n!==e**BigInt(this.p) || norm(product)!==4n*n || fixed!==(x+w===y+z))
        throw new Error("Inconsistent quaternion identity");
      const gaps=[x-y,y-z,z-w], scale=gaps.reduce(gcd);
      function isSquare(v){
        if(v<2n)return true;
        let r=v;
        while(r*r>v)r=(r+v/r)/2n;
        return r*r===v;
      }
      return {e,roots,q,product,image,n,fixed,delta:abs(x+w-y-z),
        ray:scale?gaps.map(g=>g/scale):null, squares:image.filter(isSquare).length};
    }

    // Absent entries are collapsed occurrences with choice 0. Every expansion
    // adds exactly four visible nodes, independently of any shared values.
    #commit(next) {
      let count = 1, changed = next.size !== this.#state.size;
      for (const [path, entry] of next) {
        if (entry.expanded) count += 4;
        const old = this.#state.get(path);
        if (old?.expanded !== entry.expanded || old?.choice !== entry.choice) changed = true;
      }
      if (count > MAX_NODES)
        throw new RangeError(`This step would show ${count} nodes. Collapse a branch to stay within the ${MAX_NODES}-node limit.`);
      if (!changed) return false;
      this.#history.push(this.#state);
      this.#state = next;
      return true;
    }

    #replace(path, expanded, choice) {
      const next = new Map(this.#state);
      for (const key of next.keys()) if (key.startsWith(path)) next.delete(key);
      if (expanded || choice) next.set(path, {expanded, choice});
      return this.#commit(next);
    }

    toggle(path) {
      const node = this.#node(path);
      if (!this.options(node.root).length) return false;
      return this.#replace(path, !node.expanded, node.choice);
    }

    choose(path, index) {
      const node = this.#node(path);
      if (!Number.isInteger(index) || index < 0 || index >= this.options(node.root).length)
        throw new RangeError(`No such choice for ${node.root}.`);
      if (node.expanded && node.choice === index) return false;
      return this.#replace(path, true, index);
    }

    expandLevel() {
      const next = new Map(this.#state);
      for (const {path, root, choice} of this.tree().leaves)
        if (this.options(root).length) next.set(path, {expanded:true, choice});
      return this.#commit(next);
    }

    collapseAll() {
      return this.#replace("r", false, this.#state.get("r")?.choice ?? 0);
    }

    reset() { return this.#commit(this.#initial()); }
    get canUndo() { return this.#history.length > 0; }
    undo() {
      if (!this.canUndo) return false;
      this.#state = this.#history.pop();
      return true;
    }

    // Follow only the first missing edge. Keep an existing alternative if
    // it contains the next root, and break duplicate-child ties by position.
    follow(roots) {
      const route = roots.map(decimal);
      if (route[0] !== this.root) throw new Error("The path must start at the current top.");
      let path = "r";
      for (let i = 1; i < route.length; i++) {
        const options = this.options(route[i-1]);
        const entry = this.#state.get(path);
        const current = entry?.choice ?? 0;
        const choice = options[current]?.includes(route[i]) ? current :
          options.findIndex(tuple => tuple.includes(route[i]));
        if (choice < 0) throw new Error(`No split of ${route[i-1]} contains ${route[i]}.`);
        const child = path + options[choice].indexOf(route[i]);
        if (!entry?.expanded || choice !== current) {
          this.choose(path, choice);
          return child;
        }
        path = child;
      }
      return null;
    }
  }

  window.SplitModel = SplitModel;
})();
