import json,xml.etree.ElementTree as ET
def load():
    d=json.load(open('pcb.json'))
    for n,b in d.items():
        r=ET.parse(n+'.xml').getroot(); parts={}
        for lp in r.iter('libpart'): parts[(lp.get('lib'),lp.get('part'))]={p.get('num'):p.get('name') for p in lp.iter('pin')}
        comps={c.get('ref'):parts.get((c.find('libsource').get('lib'),c.find('libsource').get('part')),{}) for c in r.find('components')}
        for f in b['fps']: f['names']=comps.get(f['ref'],{})
    return d
