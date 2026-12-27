"use strict";

// Run with node test-browser.cjs [--webkit]. Requires playwright-core and
// installed Chrome (optionally CHROME_PATH) or Playwright's WebKit browser.
const assert = require("node:assert/strict");
const {join} = require("node:path");
const {pathToFileURL} = require("node:url");
const {chromium, webkit} = require("playwright-core");

const url = pathToFileURL(join(__dirname, "index.html")).href;
const useWebKit = process.argv.includes("--webkit");
const node = (page, path) => page.locator(`#graph [data-path="${path}"]`);
const example = (page, root) => page.locator(`#examples [data-example="${root}"]`);

async function totals(page) {
  return page.locator("#totals").evaluate(({dataset: d}) =>
    [d.original, d.sum, d.terms, d.depth, d.distinct]);
}

// Rebuild the calculation from the on-screen occurrences without calling
// the model. Equal siblings have different paths and each contributes once.
async function tree(page, p, root, terms = 4, depth = 1) {
  const rows = await page.locator("#graph [data-path]").evaluateAll(nodes =>
    nodes.map(({dataset: d}) => [d.path, d.root]));
  const roots = new Map(rows);
  assert.equal(roots.size, rows.length, "duplicate occurrence path");
  assert.equal(roots.get("r"), String(root));
  const power = x => BigInt(x) ** BigInt(p);
  const sum = xs => xs.reduce((s, x) => s + power(x), 0n);
  const leaves = [];
  for (const [path, value] of roots) {
    assert.match(path, /^r[0-3]*$/);
    assert.match(value, /^\d+$/);
    if (path !== "r") assert(roots.has(path.slice(0, -1)), `orphan ${path}`);
    const children = [0, 1, 2, 3].map(i => roots.get(path + i)).filter(x => x !== undefined);
    if (!children.length) {
      leaves.push(value);
      continue;
    }
    assert.equal(children.length, 4, `incomplete split at ${path}`);
    assert(children.every((x, i) => BigInt(x) < BigInt(value) &&
      (!i || BigInt(x) >= BigInt(children[i - 1]))), `invalid child order at ${path}`);
    assert.equal(sum(children), power(value), `invalid identity at ${path}`);
  }
  assert.equal(leaves.length, terms);
  assert.equal(Math.max(...rows.map(([path]) => path.length - 1)), depth);
  assert.equal(sum(leaves), power(root));
  assert.deepEqual(await totals(page),
    [power(root), sum(leaves), terms, depth, new Set(leaves).size].map(String));
  return roots;
}

function tuple(roots, expected, path = "r") {
  assert.deepEqual([0, 1, 2, 3].map(i => roots.get(path + i)), expected.map(String));
}

async function equation(page, values) {
  const text = (await page.locator("#equation").textContent()).replace(/[,\s]/g, "");
  let start = 0;
  for (const value of values) {
    const index = text.indexOf(String(value), start);
    assert(index >= 0, `missing ${value} in ${text}`);
    start = index + String(value).length;
  }
}

async function shared(page, root, count) {
  const before = await totals(page);
  await page.click('[data-mode="shared"]');
  const label = page.locator(`#graph [data-root="${root}"]`);
  assert.equal(await label.count(), 1);
  assert.equal(await label.getAttribute("data-count"), String(count));
  assert.deepEqual(await totals(page), before);
  await page.click('[data-mode="tree"]');
  assert.deepEqual(await totals(page), before);
}

async function desktop(page) {
  const select = root => example(page, root).click();
  const snapshot = page.locator("#snapshot");
  const checkFirst = () => tree(page, 4, 5463);
  assert.equal(await snapshot.inputValue(), "p4-20m");
  tuple(await checkFirst(), [410, 1412, 3910, 5055]);
  await equation(page, [5463, 410, 1412, 3910, 5055]);

  const child = node(page, "r1");
  await child.focus();
  await page.keyboard.press("Enter");
  tuple(await tree(page, 4, 5463, 7, 2), [120, 480, 1088, 1260], "r1");
  await child.press("Space");
  await checkFirst();
  await page.click("#undo");
  await tree(page, 4, 5463, 7, 2);
  await page.click("#collapse");
  await tree(page, 4, 5463, 1, 0);
  await page.click("#reset");
  await checkFirst();

  const width = async () => (await node(page, "r").boundingBox()).width;
  const initial = await width();
  await page.click("#zoomIn");
  const enlarged = await width();
  assert(enlarged > initial, "zoom in increases node size");
  await page.click("#zoomOut");
  assert(await width() < enlarged, "zoom out decreases node size");
  await page.click("#fit");
  await checkFirst();
  // Zoom until the viewport can move, then check pointer and keyboard panning.
  await page.focus("#viewport");
  await page.keyboard.press("=");
  await page.keyboard.press("=");
  const startX=(await node(page,"r").boundingBox()).x;
  const vp=await page.locator("#viewport").boundingBox();
  await page.mouse.move(vp.x+50,vp.y+40);
  await page.mouse.down();
  await page.mouse.move(vp.x+105,vp.y+40,{steps:5});
  await page.mouse.up();
  assert((await node(page,"r").boundingBox()).x>startX+30);
  await page.focus("#viewport");
  await page.keyboard.press("ArrowRight");
  assert((await node(page,"r").boundingBox()).x<startX+15);
  await page.keyboard.press("f");
  assert.equal(await width(),initial);

  await page.click("#arithmetic");
  assert.match(await page.locator("#content").innerText(),/890,686,361,008,161/);
  await page.keyboard.press("Escape");
  await page.click("#stats");
  assert.match(await page.locator("#content").innerText(),/813,713/);
  await page.click("#close");
  await select(14314293);
  await page.click("[data-shape]");
  assert.match(await page.locator("#content").innerText(),/475,425,551/);
  assert.match(await page.locator("#content").innerText(),/2.320 parts per million/);
  await page.click("#close");

  const filters = {nested: 5463, choices: 31127, repeated: 325193,
    isolated: 279553, shared: 1285200, zero: 422481};
  const cards = page.locator("#examples [data-example]:visible");
  const all = await cards.count();
  for (const [filter, root] of Object.entries(filters)) {
    await page.selectOption("#filter", filter);
    assert(await example(page, root).isVisible(), filter);
    assert(await cards.count() < all, `filter did not narrow examples: ${filter}`);
  }
  await page.selectOption("#filter", "all");
  assert.equal(await cards.count(), all);

  for (const [root, options, chosen, expected] of [
    [31127, 2, 1, [2495, 11998, 16430, 30320]],
    [18590607, 6, 5, [6853680, 9709380, 12279510, 17105643]],
    [5640243, 5, 4, [2999675, 3240930, 4147024, 4786670]]
  ]) {
    await select(root);
    const original = await tree(page, 4, root);
    await page.click("#choice");
    assert.equal(await page.locator("[data-choice]:visible").count(), options);
    await page.click(`[data-choice="${chosen}"]`);
    assert.equal(await page.locator("[data-choice]:visible").count(), 0);
    tuple(await tree(page, 4, root), expected);
    await equation(page, [root, ...expected]);
    await page.click("#undo");
    assert.deepEqual(await tree(page, 4, root), original);
  }

  await select(325193);
  tuple(await tree(page, 4, 325193), [110135, 244580, 244580, 249568]);
  await shared(page, 244580, 2);
  await tree(page, 4, 325193);
  await select(124609);
  const scaled = await tree(page, 4, 124609);
  await page.click("#reduce");
  await equation(page, [353, 30, 120, 272, 315]);
  assert.deepEqual(await tree(page, 4, 124609), scaled);
  await page.click("#reduce");
  await equation(page, [124609, 10590, 42360, 96016, 111195]);
  await page.click("#nextLevel");
  await tree(page, 4, 124609, 16, 2);
  assert.equal((await totals(page))[4], "10");
  await shared(page, 3600, 2);
  await tree(page, 4, 124609, 16, 2);
  await page.click("#build");
  await page.click('[data-construct="3"]');
  await tree(page,4,353**3);
  for(const d of [2,3]){
    await page.click("#nextLevel");
    await tree(page,4,353**3,4**d,d);
  }
  await page.click("#fit");
  assert(await page.evaluate(()=>{
    const b=document.getElementById("viewport").getBoundingClientRect();
    return [...document.querySelectorAll(".node")].every(el=>{
      const a=el.getBoundingClientRect();
      return a.left>=b.left&&a.right<=b.right&&a.top>=b.top&&a.bottom<=b.bottom;
    });
  }),"Fit keeps all 85 construction nodes in bounds");
  await page.click("#undo");
  await tree(page,4,353**3,16,2);

  const route = [10496817, 10308681, 2664444, 2377620, 1748160, 451840, 38400];
  await select(route[0]);
  let path = "r";
  for (let d = 1; d < route.length; d++) {
    if (d > 1) await page.click("#follow");
    const roots = await tree(page, 4, route[0], 1 + 3 * d, d);
    const i = [0, 1, 2, 3].find(i => roots.get(path + i) === String(route[d]));
    assert.notEqual(i, undefined, `missing path step to ${route[d]}`);
    path += i;
  }

  await select(279553);
  await tree(page, 4, 279553);
  for (const root of [422481, 12197457]) {
    await select(root);
    assert.equal((await tree(page, 4, root)).get("r0"), "0");
  }
  for (const [source, count] of [["p4-20m", 54], ["p4-16m", 50], ["p4-14m", 47], ["p4-12m", 46]]) {
    if (await snapshot.inputValue() !== source) await snapshot.selectOption(source);
    if (source === "p4-12m") assert(!await example(page, 12197457).isVisible());
    await select(source==="p4-20m"?1285200:source==="p4-16m"?1951600:142800);
    assert.equal(await page.locator("#graph [data-parent]").count(), 5);
    assert.match(await page.locator("#hubCount").innerText(), new RegExp(`\\b${count}\\b`));
  }
  await snapshot.selectOption("p4-small");
  tuple(await tree(page, 4, 353), [30, 120, 272, 315]);
  await page.click('[data-p="5"]');
  assert(!await page.locator("#shape").isVisible());
  tuple(await tree(page, 5, 144), [27, 84, 110, 133]);
  await page.click('[data-p="3"]');
  await select(7);
  tuple(await tree(page, 3, 7), [1, 1, 5, 6]);
  // This parent uses its third alternative for the featured shared child.
  await page.click('[data-example="hub"]');
  await page.click('[data-parent="36"]');
  const parentEquation=await page.locator("#equation").textContent();
  await page.click("#openParent");
  assert.equal(await page.locator("#equation").textContent(),parentEquation);
  assert([...(await tree(page,3,36)).values()].includes("28"));
  await page.click('[data-p="2"]');
  tuple(await tree(page, 2, 5), [0, 0, 3, 4]);
  await page.click('.viewMode [data-mode="shared"]');
  assert.equal(await page.locator('#graph [data-root="0"]').count(),2);
  await select(4);
  tuple(await tree(page, 2, 4), [2, 2, 2, 2]);
  await node(page, "r0").click();
  const single = await tree(page, 2, 4, 7, 2);
  tuple(single, [1, 1, 1, 1], "r0");
  assert(!single.has("r10"));
  await page.click('.viewMode [data-mode="shared"]');
  await page.click('#graph [data-root="2"]');
  assert.equal(await page.locator("#content .path").count(),4);
  await page.click('#content [data-toggle="r1"]');
  await page.click('.viewMode [data-mode="tree"]');
  const twice=await tree(page,2,4,10,2);
  assert(twice.has("r10")&&twice.has("r00")&&!twice.has("r20"));

  // Two copies of 6 can use different whole tuples in one diagram.
  await select(9);
  for(const [path,i] of [["r",1],["r2",1],["r3",2]]){
    if(path!=="r")await node(page,path).click();
    await page.click("#choice");
    await page.click(`[data-choice="${i}"]`);
  }
  const different=await tree(page,2,9,10,2);
  tuple(different,[1,1,3,5],"r2");
  tuple(different,[3,3,3,3],"r3");
  await page.click('.viewMode [data-mode="shared"]');
  assert.equal(await page.locator('#graph [data-root="6"]').count(),1);
  assert.equal(await page.locator('#graph [data-option]').count(),2);
  await page.click('#graph [data-option="3"]');
  assert.equal(await page.locator("#content .path").count(),1);
  await page.click('#content [data-trace="r3"]');
  assert.deepEqual(await tree(page,2,9,10,2),different);
  await page.click('[data-p="4"]');
  await snapshot.selectOption("p4-14m");
  await select(5463);
  await checkFirst();
}

async function phone(page) {
  const checkWidth = async () => assert(await page.evaluate(() =>
    document.documentElement.scrollWidth <= window.innerWidth &&
    [...document.querySelectorAll(".node, #content, #equation, .identity")].every(el=>
      el.scrollWidth <= el.clientWidth+1)), "horizontal overflow or clipped label");
  await tree(page, 4, 5463);
  await checkWidth();
  await page.tap("#shape");
  await checkWidth();
  await page.tap("#close");
  await node(page, "r1").tap();
  tuple(await tree(page, 4, 5463, 7, 2), [120, 480, 1088, 1260], "r1");
  await checkWidth();
  await node(page, "r1").tap();
  await tree(page, 4, 5463);
  await page.tap("#browse");
  await example(page, 31127).tap();
  await tree(page, 4, 31127);
  await page.tap("#choice");
  await page.tap('[data-choice="1"]');
  tuple(await tree(page, 4, 31127), [2495, 11998, 16430, 30320]);
  await checkWidth();
  await page.setViewportSize({width:320,height:680});
  await page.tap("#browse");
  await example(page,5640243).tap();
  await tree(page,4,5640243);
  await checkWidth();
  await page.tap("#choice");
  await checkWidth();
  await page.tap('[data-choice="4"]');
  await tree(page,4,5640243);
  await checkWidth();
}

async function families(page) {
  const checkSize=async(leaves,ways)=>{
    assert.equal(await page.locator("#symbolTree [data-id]").count(),1+4*(leaves-1)/3);
    const stats=await page.locator("#familyStats b").allTextContents();
    assert.equal(stats[0],String(leaves));
    if(ways)assert.equal(stats[2],ways);
    assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth &&
      document.getElementById("treeScroll").scrollWidth<=document.getElementById("treeScroll").clientWidth));
  };
  await page.goto(url+"#families");
  await page.reload(); // Direct entry, independent of the previous catalog example.
  await page.waitForSelector("#symbolTree [data-id]");
  await checkSize(88,"1");
  await page.click('#symbolTree [data-id="r1"]');
  await page.click("#fold");
  await checkSize(73);
  await page.click("#familyUndo");
  await checkSize(88);
  await page.click('[data-size="17"]');
  await checkSize(52,"806,676");
  await page.click("#countMath");
  assert.match(await page.textContent("#content"),/5,679,496/);
  await page.click("#close");
  await page.click("#familyCollapse");
  await checkSize(4);
  await page.click("#familyFull");
  await page.click("#branches button:last-child");
  assert.equal(await page.locator("#symbolTree [data-id]").count(),85);
  await page.click("#enlarge");
  await page.click("#enlarge");
  await page.click("#branches button:first-child");
  await checkSize(88);
  for(const [key,n] of [["extended",88],["original",16],["lift",100],["single",16]]) {
    await page.click('[data-plan="'+key+'"]');
    await checkSize(n);
    await page.click("#evidence");
    await page.click("#replay");
    await page.waitForFunction(()=>document.querySelector("#proofLog").textContent.startsWith("Finite checks passed"));
    await page.click("#close");
  }
  await page.locator("#extra").press("End");
  await checkSize(76);
  await page.locator("#extra").press("Home");
  await checkSize(4);
  await page.click('a[href="#catalog"]');
  await node(page,"r1").click();
  await tree(page,4,5463,7,2);
  await page.click('a[href="#families"]');
  await page.waitForSelector("#symbolTree");
  await checkSize(4);
  await page.click('a[href="#catalog"]');
  await page.waitForSelector("#catalog");
  await tree(page,4,5463,7,2);
}

async function run() {
  const browser = useWebKit ? await webkit.launch({executablePath:process.env.WEBKIT_PATH}) : await chromium.launch(
    process.env.CHROME_PATH ? {executablePath: process.env.CHROME_PATH} : {channel: "chrome"});
  try {
    for (const [test, width, height] of [[desktop, 1280, 690], [phone, 390, 844]]) {
      const context = await browser.newContext({offline: true, viewport: {width, height},
        hasTouch: test === phone, isMobile: test === phone, reducedMotion: "reduce"});
      const errors = [];
      const page = await context.newPage();
      page.setDefaultTimeout(5000);
      page.on("pageerror", e => errors.push(e.message));
      page.on("request", req => {
        if (!/^(file|data|blob):/.test(req.url())) errors.push(`External request to ${req.url()}`);
      });
      page.on("requestfailed", req => errors.push(`Failed to load ${req.url()}`));
      await page.goto(url);
      await test(page);
      await families(page);
      assert.deepEqual(errors, []);
      await context.close();
      console.log(`Passed offline ${useWebKit ? "WebKit" : "Chrome"} ${test.name} (${width} × ${height})`);
    }
  } finally {
    await browser.close();
  }
}

run().catch(error => {
  console.error(error);
  process.exitCode = 1;
});
