"""orig.py: the original game (orig/dino_game/*.ts, unchanged, compiled in Chromium by the TypeScript compiler) on a canvas of WIDTH x 150
with a clock of 1000/60 ms a frame. Keys come from a script "FRAME down|up CODE"; the random numbers of the obstacles come from the same
generator as in the test build of our game. Writes one line of state a frame and pictures of the canvas.
orig.py WIDTH FRAMES KEYS.json OUT.txt [shots, frame numbers with commas] [prefix] [scale]"""
import asyncio, json, os, sys, base64
from playwright.async_api import async_playwright
os.chdir(os.path.dirname(os.path.abspath(__file__)))
W, N, keys, out = int(sys.argv[1]), int(sys.argv[2]), json.load(open(sys.argv[3])), sys.argv[4]
shots = [int(x) for x in sys.argv[5].split(',')] if len(sys.argv) > 5 and sys.argv[5] else []
prefix = sys.argv[6] if len(sys.argv) > 6 else 'o'
ST = {'https://o/assert.js': 'export function assert(x,m){if(!x)throw new Error("assert "+(m||""))}',
      'https://o/load_time_data.js': 'export const loadTimeData={valueExists:()=>false,getValue:()=>"",getString:()=>""};',
      'https://o/constants.js': 'export const HIDDEN_CLASS="hidden";'}
HTML = f'''<html><body style="margin:0;background:#fff"><div id="main-frame-error" class="interstitial-wrapper"><div class="icon icon-offline"></div></div>
<div id="offline-resources"><img id="offline-resources-1x" src="https://o/s1.png"></div><template id="audio-resources"><audio id="offline-sound-press" src="data:,AAAA"></audio><audio id="offline-sound-hit" src="data:,AAAA"></audio><audio id="offline-sound-reached" src="data:,AAAA"></audio></template>
<style>#main-frame-error{{width:{W}px}}</style></body></html>'''
async def main():
    async with async_playwright() as p:
        b = await p.chromium.launch(); pg = await b.new_page(viewport={'width': max(W, 700), 'height': 300})
        pg.on('pageerror', lambda e: print('E', str(e)[:300])); pg.on('console', lambda m: print('C', m.text[:200]))
        await pg.goto('about:blank')
        await pg.add_script_tag(path=os.environ['TYPESCRIPT'])
        mods = {}
        for f in os.listdir('dino_game'):
            js = await pg.evaluate('s=>ts.transpileModule(s,{compilerOptions:{target:"ES2022",module:"ES2022",useDefineForClassFields:false}}).outputText', open('dino_game/' + f).read())
            mods['https://o/dino_game/' + f.replace('.ts', '.js')] = js.replace('chrome://resources/js/', 'https://o/')
        mods.update(ST)
        async def route(r):
            u = r.request.url
            if u in mods: await r.fulfill(body=mods[u], content_type='text/javascript', headers={'access-control-allow-origin': '*'})
            elif u.endswith('s1.png'): await r.fulfill(path='100-offline-sprite.png')
            elif u == 'https://o/': await r.fulfill(body=HTML, content_type='text/html')
            else: await r.abort()
        await pg.route('**/*', route)
        await pg.add_init_script('''(()=>{let now=1000,q=[],id=0,s=1;const R=Math.random,F=Math.floor;Math.floor=x=>F(x+1e-6);/* 5.9999999 after 1200 steps of 0.001 is 6 */performance.now=()=>now;
          window.requestAnimationFrame=f=>{q.push([++id,f]);return id};window.cancelAnimationFrame=i=>{q=q.filter(e=>e[0]!==i)};
          window.__frame=n=>{now=1000+n*1000/60;const a=q;q=[];for(const e of a)e[1](now)};
          Math.random=()=>{const st=new Error().stack;if(!/obstacle\\.js|addNewObstacle/.test(st))return R();s=(s*75+74)%65537;return s/65537}})()''')
        await pg.goto('https://o/')
        r = await pg.evaluate('''async([N,keys,shots])=>{
          const m=await import('https://o/dino_game/offline.js');// every sum of time is a whole number of frames and every sum of 0.001 has no rounding error of a double: the code is not changed, only its fields round what they are given
          const field=(c,n,f)=>Object.defineProperty(c.prototype,n,{get(){return this['$'+n]},set(v){this['$'+n]=f(v)}});
          const time=v=>Math.round(v*60/1000)*1000/60,sum=v=>Math.round(v*1e6)/1e6;
          for(const n of ['runningTime','invertTimer'])field(m.Runner,n,time);
          for(const n of ['currentSpeed','distanceRan'])field(m.Runner,n,sum);
          field((await import('https://o/dino_game/distance_meter.js')).DistanceMeter,'flashTimer',time);
          field((await import('https://o/dino_game/trex.js')).Trex,'timer',time);
          field((await import('https://o/dino_game/obstacle.js')).Obstacle,'timer',time);
          const r=m.Runner.initializeInstance('.interstitial-wrapper');
          await new Promise(f=>setTimeout(f,300));
          const L=[],P={};let dead=false,low=false;const held=new Set();const c=r.canvas;
          const set=()=>{r.currentSpeed=Math.min(6,6*r.dimensions.width/600*1.2)};set();
          for(let n=0;n<N;n++){
            if(keys.length&&keys[0][0]===n)r.time=performance.now();
            for(const k of keys)if(k[0]===n){document.dispatchEvent(new KeyboardEvent(k[1]==='down'?'keydown':'keyup',{keyCode:k[2]}));if(k[2]!==40)held[k[1]==='down'?'add':'delete'](k[2]);else low=k[1]==='down'}
            if(held.size&&!keys.some(k=>k[0]===n&&k[1]==='down'&&k[2]!==40))document.dispatchEvent(new KeyboardEvent('keydown',{keyCode:[...held][0]}));   // the repeat of a held key
            if(low&&r.tRex&&r.playing&&!r.tRex.jumping&&!r.tRex.ducking&&!keys.some(k=>k[0]===n&&k[2]===40))document.dispatchEvent(new KeyboardEvent('keydown',{keyCode:40}));
            // the first key also runs an update of its own and counts the time since the last blink as running time: not in our game
            if(keys.length&&keys[0][0]===n){set();r.runningTime=0;r.time=performance.now()}
            // a canvas below 600 starts slower (setSpeed, offline.ts:490); in this version `dimensions` and DEFAULT_DIMENSIONS are one object, so the rule never applies: put back
            if(dead&&!r.crashed)set();
            window.__frame(n+1);dead=r.crashed;
            if(r.playingIntro){r.__i=(r.__i||0)+1;if(r.__i===24)r.startGame()}
            const h=r.horizon,t=r.tRex;
            L.push([n,r.playing?1:0,r.crashed?1:0,t.xPos,t.yPos,t.ducking?1:0,r.inverted?1:0,r.distanceMeter.digits.join(''),r.distanceMeter.achievement?1:0,h.obstacles.map(o=>o.typeConfig.type[0]+o.typeConfig.type[6]+o.size+'@'+o.xPos+','+o.yPos+(o.typeConfig.numFrames?'f'+o.currentFrame:'')).join(' '),r.currentSpeed.toFixed(3)].join('|'));
            if(shots.includes(n))P[n]=c.toDataURL();
          }
          return [L,P]}''', [N, keys, shots])
        open(out, 'w').write('\n'.join(r[0]))
        for n, d in r[1].items(): open(f'{prefix}{n}.png', 'wb').write(base64.b64decode(d.split(',')[1]))
        await b.close()
asyncio.run(main())
