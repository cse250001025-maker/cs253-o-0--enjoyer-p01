#!/usr/bin/env python3
"""Validate C3 raw data, summarize five runs and draw dependency-free SVG figures."""
import csv
import html
import math
import statistics as st
from collections import defaultdict
from pathlib import Path

RAW = Path('results/raw')
OUT = Path('results/figures')
COLORS = ('#1764a0', '#b74b12', '#217848', '#8c4ca2', '#626b73')

def read(name):
    with (RAW/name).open(newline='') as f:
        reader = csv.DictReader(f)
        rows = list(reader)
    if not rows or any(None in r or None in r.values() for r in rows):
        raise ValueError(f'empty or malformed CSV: {name}')
    return rows

def series(groups):
    result = {}
    for label, points in groups.items():
        result[label] = []
        for x, samples in sorted(points.items()):
            if set(samples) != set(range(5)):
                raise ValueError(f'{label} at {x}: expected repetitions 0..4')
            values = list(samples.values())
            result[label].append((x, st.mean(values), st.stdev(values)))
    return result

def chart(name, title, xlabel, ylabel, data, caption, logx=False, logy=False):
    """Axes show units; whiskers show one sample SD, clipped at plot lower limit."""
    xs = [p[0] for points in data.values() for p in points]
    highs = [y+sd for points in data.values() for _,y,sd in points]
    lows = [max(y-sd, y/100) for points in data.values() for _,y,sd in points if y > 0]
    xmin, xmax = min(xs), max(xs)
    ymin = min(lows)*0.7 if logy else 0
    ymax = max(highs)*1.18 or 1
    if logy: ymax = max(ymax, ymin*2)
    fx = math.log10 if logx else float
    fy = math.log10 if logy else float
    if xmin == xmax: xmax = xmin+1
    X = lambda x: 100+650*(fx(x)-fx(xmin))/(fx(xmax)-fx(xmin))
    Y = lambda y: 405-290*(fy(max(y,ymin) if logy else y)-fy(ymin))/(fy(ymax)-fy(ymin))
    esc = html.escape
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" width="1000" height="650" viewBox="0 0 1000 650">',
           '<rect width="1000" height="650" fill="white"/>',
           '<g font-family="sans-serif" fill="#172b40">',
           f'<text x="35" y="38" font-size="22" font-weight="bold">{esc(title)}</text>',
           '<text x="35" y="65" font-size="13">Five runs per point; whiskers: +/-1 sample standard deviation</text>']
    for x in sorted(set(xs)):
        sx = X(x)
        svg += [f'<path d="M{sx},115V405" stroke="#e1e5eb"/>',
                f'<text x="{sx}" y="430" text-anchor="middle" font-size="13">{x:g}</text>']
    for i in range(6):
        value = 10**(fy(ymin)+(fy(ymax)-fy(ymin))*i/5) if logy else ymax*i/5
        sy = Y(value)
        svg += [f'<path d="M100,{sy}H750" stroke="#e1e5eb"/>',
                f'<text x="90" y="{sy+5}" text-anchor="end" font-size="12">{value:.3g}</text>']
    svg += ['<path d="M100,115V405H750" fill="none" stroke="#172b40"/>',
            f'<text x="420" y="464" text-anchor="middle" font-size="16">{esc(xlabel)}</text>',
            f'<text transform="translate(23 260) rotate(-90)" text-anchor="middle" font-size="15">{esc(ylabel)}</text>']
    for index, (label, points) in enumerate(data.items()):
        color = COLORS[index%len(COLORS)]
        predicted = 'predicted' in label
        dash = ' stroke-dasharray="7 5"' if predicted else ''
        coords = ' '.join(f'{X(x):.2f},{Y(y):.2f}' for x,y,_ in points)
        svg.append(f'<polyline points="{coords}" fill="none" stroke="{color}" stroke-width="2.5"{dash}/>')
        for x,y,sd in points:
            sx,sy,lo,hi = X(x),Y(y),Y(max(y-sd,ymin)),Y(y+sd)
            svg += [f'<path d="M{sx},{lo}V{hi} M{sx-4},{lo}H{sx+4} M{sx-4},{hi}H{sx+4}" stroke="{color}"/>',
                    f'<circle cx="{sx}" cy="{sy}" r="3.5" fill="{color}"/>']
        ly = 132+index*44
        svg += [f'<path d="M775,{ly}h27" stroke="{color}" stroke-width="3"{dash}/>']
        # Keep legends within the canvas by wrapping long labels.
        words = label.split(); lines = ['']
        for word in words:
            if len(lines[-1])+len(word)>22: lines.append('')
            lines[-1] += (' ' if lines[-1] else '')+word
        for offset,line in enumerate(lines):
            svg.append(f'<text x="810" y="{ly+4+offset*15}" font-size="12">{esc(line)}</text>')
    import textwrap
    for i,line in enumerate(textwrap.wrap(caption, 116)):
        svg.append(f'<text x="35" y="{510+i*19}" font-size="13">{esc(line)}</text>')
    svg.append('</g></svg>')
    (OUT/f'{name}.svg').write_text('\n'.join(svg)+'\n')

def main():
    OUT.mkdir(parents=True, exist_ok=True)
    rows = read('adversarial.csv')
    groups = defaultdict(lambda: defaultdict(dict))
    checks = []
    unique = set()
    for r in rows:
        f,k,rep,b = r['family'],int(r['k']),int(r['rep']),r['backend']
        key = f,k,rep,b
        if key in unique: raise ValueError('duplicate adversarial sample')
        unique.add(key)
        n,updates = int(r['n']),int(r['updates'])
        if int(r['seed']) != 20260928+rep or r['counters_on'] != '1': raise ValueError('bad provenance')
        for metric,column,scale in [('time','total_ns',1000*updates),
                                    ('cp','cp_vertices',updates),('search','search_vertices',updates)]:
            groups[(f,metric,b)][k][rep] = int(r[column])/scale
        if b == 'A' or f in ('chain_propagate','diamond_toggle'):
            expected = updates*(n if b == 'A' or f == 'diamond_toggle' else k)
            checks.append((f,k,rep,b,'cp_vertices','equals',expected,int(r['cp_vertices'])))
        if b == 'B' and f == 'chain_reorder':
            checks.append((f,k,rep,b,'search_vertices','at_least',k*(k+1),int(r['search_vertices'])))
    expected_keys = {(f,k,rep,b) for f in ('chain_reorder','chain_propagate','diamond_toggle')
                     for k in (64,256,1024) for rep in range(5) for b in ('A','B')}
    if unique != expected_keys: raise ValueError('incomplete adversarial grid')
    summary = []
    for family in ('chain_reorder','chain_propagate','diamond_toggle'):
        for metric in ('time','cp'):
            data = series({b:groups[family,metric,b] for b in ('A','B')})
            if metric == 'cp':
                sizes = sorted(groups[family,metric,'A'])
                data['A predicted'] = [(k, 3*k+1 if family=='diamond_toggle' else 2*k, 0) for k in sizes]
                if family != 'chain_reorder':
                    data['B predicted'] = [(k,3*k+1 if family=='diamond_toggle' else k,0) for k in sizes]
            chart(f'{family}_{metric}', family.replace('_',' ')+(' update time' if metric=='time' else ' propagation work'),
                  'Family size k (log scale)', 'Time per update (us, log scale)' if metric=='time' else 'CP vertices per update (count)',
                  data, 'Generated by scripts/plot_c3.py from results/raw/adversarial.csv. '+
                  ('Measured production updates; setup and validation excluded. Logarithmic x and y axes.' if metric=='time' else
                   'Dashed curves are predictions committed before collection; overlapping curves indicate agreement. Logarithmic x axis.'),
                  logx=True,logy=metric=='time')
            for b in ('A','B'):
                for k,mean,sd in data[b]: summary.append((family,metric,k,b,5,mean,sd))
    data = series({'B measured':groups['chain_reorder','search','B']})
    data['B predicted minimum'] = [(k,k+1,0) for k in (64,256,1024)]
    chart('chain_reorder_search','Chain reorder: affected search region','Family size k (log scale)',
          'Search vertices per insertion (count)',data,
          'Generated by scripts/plot_c3.py from results/raw/adversarial.csv. Dashed line: prior lower-bound prediction. Logarithmic x axis.',logx=True)

    random = read('incr.csv')
    rg = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
    random_keys = set()
    for r in random:
        n,rep = int(r['n']),int(r['rep'])
        key = n,rep,int(r['step'])
        if key in random_keys or int(r['seed']) != 20260928+rep or r['counters_on'] != '1':
            raise ValueError('duplicate random update or invalid provenance')
        random_keys.add(key)
        for name,col in [('A complete','a_complete_ns'),('B complete','b_complete_ns'),
                         ('A ordering','a_order_only_ns'),('B ordering','b_order_only_ns'),('B search','affected_vertices')]:
            value = int(r[col])
            if value < 0: raise ValueError('C3 requires all A samples')
            rg[name][n][rep].append(value if name=='B search' else value/1000)
    if random_keys != {(n,rep,step) for n in (128,512,2048) for rep in range(5) for step in range(128)}:
        raise ValueError('incomplete random insertion grid')
    def random_series(names):
        return series({name:{n:{rep:st.mean(v) for rep,v in reps.items()} for n,reps in rg[name].items()} for name in names})
    for kind,names in [('complete',('A complete','B complete')),('ordering',('A ordering','B ordering')),('region',('B search',))]:
        data = random_series(names)
        chart('random_'+kind,'Random acyclic insertions: '+kind,'Number of tasks V (log scale)',
              'Search vertices per update (count)' if kind=='region' else 'Time per insertion (us, log scale)',data,
              'Generated by scripts/plot_c3.py from results/raw/incr.csv. First average updates within each run, then show mean and sample SD across five runs. Logarithmic x'+(' and y axes.' if kind!='region' else ' axis.'),logx=True,logy=kind!='region')
        for b,points in data.items():
            for n,mean,sd in points: summary.append(('random',kind,n,b,5,mean,sd))
    static = read('skew.csv')
    sg = defaultdict(lambda:defaultdict(dict))
    static_keys = set()
    for r in static:
        key = r['algo'],float(r['alpha']),int(r['rep'])
        if key in static_keys or int(r['seed']) != 20260928+int(r['rep']) or r['counters_on'] != '1':
            raise ValueError('duplicate static sample or invalid provenance')
        static_keys.add(key)
        sg[r['algo']][float(r['alpha'])][int(r['rep'])] = int(r['time_ns'])/1e6
        n,m = int(r['n']),int(r['m'])
        expected = m if r['algo']=='B_dfs' else 2*m
        checks.append(('static',n,int(r['rep']),r['algo'],'edge_scans','equals',expected,int(r['edges_scanned'])))
    if static_keys != {(algo,alpha,rep) for algo in ('A_kahn_queue','A_kahn_heap','B_dfs')
                       for alpha in (0.0,0.5,1.0,1.5,2.0) for rep in range(5)}:
        raise ValueError('incomplete static experiment grid')
    chart('static_skew','Static ordering at fixed V='+str(n)+', E='+str(m),
          'Skew exponent alpha (dimensionless)','Time per ordering (ms)',series(sg),
          'Generated by scripts/plot_c3.py from results/raw/skew.csv. Fixed V,E; counts predict equal scan work across skew, but locality can change runtime.')
    with (OUT/'summary.csv').open('w',newline='') as f:
        writer=csv.writer(f); writer.writerow(('family','metric','size','backend','runs','mean','sample_stdev'));writer.writerows(summary)
    with (OUT/'prediction_checks.csv').open('w',newline='') as f:
        writer=csv.writer(f);writer.writerow(('family','size','rep','backend','metric','relation','predicted','measured','supported'))
        for row in checks:
            ok = row[6]==row[7] if row[5]=='equals' else row[7]>=row[6]
            writer.writerow((*row,ok))
    print(f'Generated 11 SVG figures, summary.csv and {len(checks)} prediction checks in {OUT}')

if __name__ == '__main__': main()
