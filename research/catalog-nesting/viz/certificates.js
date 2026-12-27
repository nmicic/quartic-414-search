// Finite checks for the two 9/7 placements in FAMILIES.md. All modular
// divisions must succeed, including those between a hit and the return.
"use strict";
const Certificates = (() => {
  function check(cond,msg) { if(!cond)throw Error(msg); }
  function pow(a,n,q){
    let r=1n;
    for(a=(a%q+q)%q;n;n>>=1n,a=a*a%q)if(n&1n)r=r*a%q;
    return r;
  }
  function orbit(row,extra) {
    const p=BigInt(row.p), second=p===353n;
    const q=second?p**3n:extra?p*p:p;
    const mod=x=>(x%q+q)%q;
    function inv(x){
      let a=q,b=mod(x),u=0n,v=1n;
      while(b){
        const d=a/b;
        [a,b]=[b,a-d*b]; [u,v]=[v,u-d*v];
      }
      check(a===1n,"Non-unit denominator at "+p);
      return mod(u);
    }
    const a=-9429145n,c=-5884542n,e=11723519n;
    const [b,d]=second?[6325290n,9511740n]:[9511740n,6325290n];
    check(343n*(e-a)===729n*(b+c+d)&&[a,b,c,d].reduce((s,x)=>s+x**4n,0n)===e**4n,"Seed");
    const k=mod(9n*inv(7n)),s=mod(k+(b+c)*inv(a)),z=mod((b-c)*inv(a));
    const h=mod((b+c+d)*inv(a*s)),u=mod(h-1n),v=mod(k**3n*h);
    const A=mod(2n*(1n-u**4n+v**4n)),B=mod(8n*(v**3n-k*(1n+u**3n)));
    const D=mod((3n*(s-k)**2n+z*z)*inv(2n*s));
    const t0=mod((2n*A*s+B)*inv(2n*D)),w0=mod(z*(t0*t0-A));
    const L=[mod(-A),0n,1n],S=[mod(B+s*A),mod(-2n*D),s],Y=[mod(-D*A),mod(B+2n*s*A),mod(-D)];
    const M=S.map((x,i)=>mod(x-k*L[i])),F=Array(5).fill(0n);
    for(let i=0;i<3;i++)for(let j=0;j<3;j++)
      F[i+j]=mod(F[i+j]+2n*S[i]*Y[j]-3n*M[i]*M[j]);
    const [f0,f1,f2,f3,f4]=F;
    const I=12n*f4*f0-3n*f3*f1+f2*f2;
    const J=72n*f4*f2*f0+9n*f3*f2*f1-27n*f4*f1*f1-27n*f3*f3*f0-2n*f2**3n;
    check(f4%p && (4n*I**3n-J**2n)%p,"Bad reduction at "+p);
    const evalAt=(co,t)=>co.reduceRight((sum,x)=>mod(sum*t+x),0n);
    const {hit:H,period:T}=row;
    const probes=extra?[H,H+T,H+2*T]:[H];
    if(second)probes.push(9487,9487+29216);
    const digits=[];
    let t=t0,w=w0,coords;
    const last=Math.max(T,...probes);
    for(let n=0;n<=last;n++){
      check(mod(w*w)===evalAt(F,t),"Off curve at "+p);
      if(n===T)check(t%p===t0%p&&w%p===w0%p,"No return at "+p);
      if(probes.includes(n)){
        const l=evalAt(L,t),m=evalAt(M,t),r=evalAt(S,t);
        const point=[2n*l,m+w,m-w,2n*(k*l+u*r),2n*(l+v*r)].map(mod);
        if(n===H)coords=point.map(x=>x%p);
        digits.push(point[row.branch-1]);
      }
      if(n===last)break;
      const inverse=inv(2n*w);
      const slope=mod((f1+t*(2n*f2+t*(3n*f3+4n*f4*t)))*inverse);
      const bend=mod((f2+t*(3n*f3+6n*f4*t)-slope*slope)*inverse);
      const step=mod((f3+4n*f4*t-2n*slope*bend)*inv(bend*bend-f4));
      w=mod(w+step*(slope+bend*step)); t=mod(t+step);
    }
    check(coords.every((x,j)=>(x===0n)===(j===row.branch-1)),"Wrong hit at "+p);
    return {p,coords,branch:row.branch,digits};
  }

  function lift(plan,hit){
    const {p,coords,digits}=hit,second=p===353n;
    const {period,hit:H}=plan.repeat;
    const [x,y,z]=digits.slice(0,3).map(v=>v/p%p);
    const lambda=pow(-3n,BigInt(period),p), shift=(y-lambda*x%p+p)%p;
    const R=second?176n:25829n,J=second?57n:7436n;
    check([x,y,z].join()===(second?"169,342,279":"51490,18585,41563"),"First digits");
    check(lambda!==1n && pow(lambda,R,p)===1n && (lambda*y+shift)%p===z,"Affine map");
    let digit=x;
    for(let j=0n;j<J;j++)digit=(lambda*digit+shift)%p;
    const base=BigInt(H)+J*BigInt(period),step=R*BigInt(period);
    const power=pow(-3n,plan.stride,p*p);
    check(!digit && plan.start>=base && (plan.start-base)%step===0n &&
      plan.stride%step===0n && power%p===1n && power!==1n,"Lift progression");
    if(second){
      check(coords.join()==="223,263,0,97,101"&&new Set(coords.map(x=>x*x%p)).size===5,"353 units");
      check(plan.start===9487n&&plan.stride===29216n&&digits[3]===115n*p*p&&
        digits[4]===175n*p*p&&(115n+60n*204n)%p===0n,"Third digit");
    }
    return "p = "+p+": first digits "+[x,y,z].join(", ")+"; return map "+lambda+"x + "+shift+
      ". Stride multiplier mod p²: "+power+(second?". Third digits: 115, 175.":".");
  }

  function separate(nodes,hits){
    let pairs=0,leaves=0;
    for(let i=0;i<nodes.length;i++)for(let j=0;j<i;j++){
      const a=nodes[i], b=nodes[j];
      check(hits.some(({p,coords,branch})=>{
        if(branch===a.branch || branch===b.branch)return false;
        const x=coords[(a.branch||5)-1]*a.num*b.den;
        const y=coords[(b.branch||5)-1]*b.num*a.den;
        return (x*x-y*y)%p!==0n;
      }),"Unseparated pair: "+a.path+", "+b.path);
      pairs++;
      if(a.branch&&b.branch&&!a.row&&!b.row)leaves++;
    }
    return {pairs,leaves};
  }

  // Yield between primes so the browser can paint progress, also on file://.
  function* replay(tree){
    const {plan,nodes}=tree, hits=[];
    for(const row of plan.rows){
      const p=BigInt(row.p), roots=row.roots.map(BigInt);
      for(let d=2n;d*d<=p;d++)check(p%d!==0n,"Composite target");
      check(p>3n&&roots.length===4&&new Set(roots).size===4&&roots.every(x=>x>0n&&x<p)&&
        roots.reduce((s,x)=>s+x**4n,0n)===p**4n,"Split identity at "+p);
      check(plan.start%BigInt(row.period)===BigInt(row.hit)&&plan.stride%BigInt(row.period)===0n,"Index progression");
      const hit=orbit(row,row===plan.repeat);
      hits.push(hit);
      yield "p = "+p+": return "+row.period+", hit "+row.hit+"; residues ("+hit.coords.join(", ")+").";
    }
    if(plan.repeat){
      const p=plan.repeat.p;
      check(plan.rows.every(r=>r.roots.every(x=>x%p!==0)),"Non-unit inner root");
      yield lift(plan,hits.find(h=>h.p===BigInt(p)));
    }
    if(hits.length>1){
      // Check the finite base only. Extra levels use the valuation proof.
      const base=nodes.filter(n=>n.depth<=4);
      const {pairs,leaves}=separate(base.map(n=>n.depth===4?{...n,row:null}:n),hits);
      check(base.length=== (hits.length===4?21:117),"Base size");
      yield "Base tree: "+pairs+" node pairs separated, including "+leaves+" leaf pairs.";
    }
  }
  return {replay};
})();
if(typeof module!=="undefined")module.exports=Certificates;
