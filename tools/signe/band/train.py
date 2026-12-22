# SPDX-License-Identifier: GPL-3.0-only
"""Fit Local accompaniment tables and evaluate exact fixed-point choices.

Each fold leaves out every performance of the same song, in every
scene. Fitted table weights see the scene preferences. Evaluation
counts performances once in each scene, without training weights.
"""
import csv
import json
import time
import numpy as np
from scipy.optimize import minimize
from scipy.sparse import csr_matrix
from cases import PATH, SHAPES, read
from mapping import PLACES, NAMES

FOLDS = 5
WIDTH = dict(enter=2,strike=2,note=7,gate=0,level=0,accent=0)
DESC = {
    'enter':('Instrument and previous participation','Add the instrument under hand'),
    'strike':('Instrument and exact sixteenth','Add preceding gap and hand attack or hold'),
    'note':('Instrument, entry and beat strength','Add preceding note, root preference and sounding hand relative to the chord'),
    'gate':('Exact space until next attack or bar end','Instrument, space and preceding articulation'),
    'level':('Instrument mean velocity relative to the player','Add the player’s instrument'),
    'accent':('Within-bar residual mean by instrument','Instrument and beat strength')}
# A short lookup keeps resolution near both tails of the entry odds.
ENTER = np.array([1,4,10,19,31,46,64,85,108,132,156,180,202,220,236,250])
LOG2 = np.log(2.)
EXP = (255-32*(np.arange(256)&3))>>np.minimum(7,np.arange(256)>>2)


def prob(v):
    return v/np.sum(v,axis=-1,keepdims=True)


def strike_weights(score):
    small = EXP[np.abs(score)*2]
    return np.stack([np.where(score>0,small,255),np.where(score>0,255,small)],axis=-1)


def note_weights(score):
    return EXP[np.max(score,axis=-1,keepdims=True)-score]


def design(keys,sizes):
    columns = np.stack([col+sum(sizes[:i]) for i,col in enumerate(keys)],axis=1)
    a=csr_matrix((np.ones(columns.size),columns.ravel(),np.arange(0,columns.size+1,len(keys))),
                 shape=(len(columns),sum(sizes)))
    return columns,a


def quantize_note(w):
    v = 4*w / LOG2
    mid = (v.min(1)+v.max(1))/2
    return np.clip(np.rint(v+7.5-mid[:,None]),0,15).astype(int)


def logit_fit(task,obs,cols,sizes,regularization,record):
    x,d = design(cols,sizes)
    dt = d.T.tocsr()
    n = obs.sum(1)
    width = obs.shape[1]
    def restore(p):
        return p.reshape(-1,width)
    def loss(w):
        score = d @ restore(w)
        score -= score.max(1,keepdims=True)
        exp = np.exp(score)
        denom = exp.sum(1)
        value = np.sum(n*np.log(denom)) - np.sum(obs*score)
        gradient = dt @ (exp*(n/denom)[:,None]-obs)
        return (value+.5*regularization*np.sum(w*w),
                gradient.ravel()+regularization*w)
    step = 0
    def observe(w):
        nonlocal step
        if step in (0,1,2,3,4,6,8,12,16,24,32,48,64,96):
            score = d@restore(w)
            record(str(step),prob(np.exp(score-score.max(1,keepdims=True))))
        step += 1
    start = np.zeros(sum(sizes)*width)
    observe(start)
    fit = minimize(loss,start,jac=True,method='L-BFGS-B',callback=observe,
                   options={'maxiter':120,'ftol':1.e-11})
    if not fit.success and fit.status!=1:
        raise RuntimeError(fit.message)
    w = restore(fit.x)
    score = d @ w
    record('float',prob(np.exp(score-score.max(1,keepdims=True))))
    if task=='strike':
        q = np.rint((w[:,1]-w[:,0]) * 2/LOG2).astype(int)
        # The two terms are exchangeable within each phase. Align the
        # wider term before packing it into four bits.
        first = q[:576].reshape(36,16)
        second = q[576:660].reshape(4,7,3)
        response = q[660:].reshape(36,3)
        response[:] = np.clip(response,-10,5)
        for phase in range(4):
            local = first[:,phase::4]
            offset = int(np.rint(-2.5-(np.percentile(local,1)+np.percentile(local,99))/2))
            local[:] = np.clip(local+offset,-10,5)
            second[phase] = np.clip(second[phase]-offset,-10,5)
        assert np.all((q >= -10) & (q <= 5))
        # Pick each rounding direction by exact training loss. At a
        # fixed context the 576 pulse offsets do not interact. The same
        # is true of each of the 84 gap and 108 contact offsets in its own pass.
        score = q[x].sum(1)
        for sweep in range(4):
            changes = 0
            for group in (0,1,2):
                ix=x[:,group]
                cost=[]
                for step in (0,-1,1):
                    bits=-(obs*np.log2(prob(strike_weights(score+step)))).sum(1)
                    v=np.bincount(ix,weights=bits,minlength=len(q))
                    v[(q+step < -10)|(q+step > 5)] = np.inf
                    cost.append(v)
                step = np.array([0,-1,1])[np.argmin(cost,axis=0)]
                changes += np.count_nonzero(step)
                q += step
                score += step[ix]
            assert np.array_equal(q[x].sum(1),score)
            record('refine'+str(sweep+1),prob(strike_weights(score)))
            if not changes:
                break
        model = {'pulse':first+10, 'gap':second, 'response':response}
        p = prob(strike_weights(q[x].sum(1)))
    else:
        q = quantize_note(w)
        p = prob(note_weights(q[x].sum(1)))
        model = {'degree':q[:72].reshape(36,2,7),'turn':q[72:104].reshape(16,2,7),
                 'hand':q[104:]}
    return model,p


def bin_count(group,weight,size):
    return np.bincount(group,weights=weight,minlength=size)


def baseline(task,shape,raw):
    tone,*other = shape
    if task=='enter':
        player,prev = other
        index = 2*tone+prev
    elif task=='strike':
        step,_,_ = other
        index = 16*tone+step
    elif task=='note':
        start,prev,hand = other
        index = 4*tone+2*start+prev%2
    else:
        index = other[-1] if task=='gate' else tone
    a = np.zeros((int(index.max())+1,raw.shape[1]))
    np.add.at(a,index,raw)
    return prob(a+.5)[index] if WIDTH[task] else (a[:,1]/np.maximum(1,a[:,0]))[index]


def fit_table(task,shape,obs,record):
    tone,*other = shape
    if task=='enter':
        player,prev = other
        ix = 2*tone+prev
        grouped = np.zeros((72,2))
        np.add.at(grouped,ix,obs)
        p = prob(obs+32*prob(grouped+.5)[ix])
        record('float',p)
        # Minimize the predictive log loss when selecting the codeword.
        q = ENTER/256
        digit = np.argmin(-p[:,0,None]*np.log(1-q) - p[:,1,None]*np.log(q),axis=1)
        # The player never accompanies itself. Remove that unused
        # diagonal so every stored pair has an actual prediction.
        play = digit[tone%9!=player].reshape(36,8,2)
        return {'play':play,'odds':ENTER}, np.stack([1-q[digit],q[digit]],axis=1)
    if task=='strike':
        pos,recent,hand = other
        return logit_fit(task,obs,[16*tone+pos,(pos%4)*21+3*recent+hand,3*tone+hand],(576,84,108),6.,record)
    if task=='note':
        start,prev,hand = other
        # Some performances return to the chord root on almost every
        # attack. Learn the distinction inside the training fold. It
        # changes only the contour model, never the allowed instruments.
        root = (prob(obs.reshape(36,-1,7).sum(1))[:,0]>.46).astype(int)
        out,p = logit_fit(task,obs,[2*tone+start,prev+16*root[tone],hand],
                          (72,32,8),18.,record)
        out['root'] = np.packbits(root,bitorder='little').astype(int)
        return out,p
    n,sy,ss=obs.T
    if task=='level':
        player, = other
        keys = [tone,tone//9*9+player]
        _,d=design(keys,(36,36))
        dt=d.T.toarray()
        w=np.linalg.solve((dt*n) @ dt.T + 12*np.eye(72),dt@sy)
        record('float',d@w)
        q=np.rint(w).astype(int)
        # The hand's fitted coefficient is almost the negative of its
        # own companion coefficient. Store only the small difference.
        return {'base':q[:36],'relative':q[36:]+q[:36]},d@q
    if task=='accent':
        q = np.rint(sy/(n+4)).astype(int)
        return {'accent':q.reshape(36,2)},q
    if task=='gate':
        articulation,spare,until=other
        # Choose a compact gate per space bin, minimizing the actual
        # squared error after clipping to the next intended attack.
        x=4*(3*tone+articulation)+spare
        lengths=np.minimum(255,np.arange(1,17)[None,:]*(until[:,None]+1))/16
        errors=n[:,None]*lengths**2-2*sy[:,None]*lengths
        total=np.zeros((432,16))
        np.add.at(total,x,errors)
        q=total.argmin(1)
        # A shared correction restores the difference between a short
        # pickup and a full bar inside the broad space bins.
        initial = np.minimum(255,(q[x]+1)*(until+1))
        record('fraction',initial/16)
        offsets = np.arange(-32,33)
        corrected = np.clip(initial[:,None]+offsets,1,np.minimum(255,16*(until[:,None]+1)))/16
        errors = n[:,None]*corrected**2-2*sy[:,None]*corrected
        losses = np.zeros((16,len(offsets)))
        np.add.at(losses,until,errors)
        best = losses.argmin(1)
        return ({'duration':q.reshape(36,3,4),'tail':offsets[best]},
                corrected[np.arange(len(until)),best[until]])
    raise KeyError(task)


def histograms(task,weights):
    width = WIDTH[task]
    k = np.prod(SHAPES[task])
    shape = np.unravel_index(np.arange(k),SHAPES[task])
    hist = np.zeros((2,FOLDS,k,width or 3))
    for scene in range(4):
        song,x,y=read(task,scene)
        if task=='gate':
            y=y/16
        bins=(song%FOLDS)*k+x
        for i,w in enumerate((np.ones(len(x)),weights[scene,song])):
            if width:
                obs=bin_count(bins*width+y,w,FOLDS*k*width).reshape(FOLDS,k,width)
            else:
                obs=np.stack([bin_count(bins,h,FOLDS*k) for h in (w,w*y,w*y*y)],axis=-1).reshape(FOLDS,k,3)
            hist[i] += obs
    return shape,hist[0],hist[1]


def measured(task,obs,p):
    if WIDTH[task]:
        return float(np.sum(-obs*np.log2(p))/max(1,obs.sum()))
    n,sy,ss = obs.T
    return float(np.sqrt(max(0,np.sum(p*p*n-2*p*sy+ss)/np.sum(n))))


def perf_by_song(task,estimates):
    width=WIDTH[task]
    before,after=(np.stack(e,axis=0) for e in zip(*estimates))
    total = np.zeros((4,910,5))
    for scene in range(4):
        song,x,y=read(task,scene)
        if task=='gate':
            y=y/16
        fold=song%FOLDS
        score=[np.ones(len(song))]
        for p in (before,after):
            pred=p[fold,x]
            if width:
                score += [-np.log2(pred[np.arange(len(y)),y]),(pred.argmax(1)==y).astype(int)]
            else:
                score += [(pred-y)**2,np.abs(pred-y)]
        total[scene]=np.stack([bin_count(song,v,910) for v in score],axis=1)
    return total


def report(task,values):
    bit=bool(WIDTH[task])
    use=values[values[:,0]>0]
    def stat(v):
        n,a,u,b,w=v.T
        return (a/n,b/n) if bit else (np.sqrt(a/n),np.sqrt(b/n))
    a,b=stat(use.sum(0))
    rng=np.random.default_rng(190)
    deltas=[]
    for _ in range(40):
        m=use[rng.integers(len(use),size=(50,len(use)))].sum(1)
        old,new=stat(m)
        deltas.extend(old-new)
    n,_,p,_,q=use.sum(0)
    return dict(songs=len(use),choices=int(round(n)),before=float(a),after=float(b),
                difference95=np.quantile(deltas,[.025,.975]).tolist(),
                **({'accuracy_before':p/n,'accuracy_after':q/n} if bit
                   else {'mae_before':p/n,'mae_after':q/n}))


def run(task,weights,curves):
    shape,raw,weighted=histograms(task,weights)
    estimates=[]
    for fold in range(FOLDS):
        train=weighted.sum(0)-weighted[fold]
        prior=baseline(task,shape,raw.sum(0)-raw[fold])
        def observe(stage,p):
            curves.append([task,fold,stage,measured(task,train,p),measured(task,raw[fold],p)])
        observe('baseline',prior)
        model,p=fit_table(task,shape,train,observe)
        observe('fixed',p)
        estimates.append((prior,p))
    model,p=fit_table(task,shape,weighted.sum(0),lambda stage,p:None)
    by_song=perf_by_song(task,estimates)
    # All four views of a song remain in the same resampling group.
    summary=report(task,by_song.mean(0))
    summary['units']=('bits per choice' if WIDTH[task] else 'sixteenths RMSE' if task=='gate' else 'velocity RMSE')
    summary['baseline'],summary['model']=DESC[task]
    summary['scenes']={name:report(task,by_song[i]) for i,name in enumerate(PLACES)}
    np.save(PATH/f'_{task}_held.npy',by_song)
    return model,summary


def dump(filename,obj):
    (PATH/filename).write_text(json.dumps(obj,indent=2,ensure_ascii=False)+'\n')


def emit(model):
    out=['/* SPDX-License-Identifier: GPL-3.0-only */',
         '/* Generated by train.py. Scene-major order, nine instruments in sg_tones order. */']
    used={}
    for key,a in model.items():
        bias={'gap':10,'accent':8,'response':10,'relative':8}.get(key,0)
        if bias:
            out.append('/* Subtract '+str(bias)+' after unpacking. */')
            a=a+bias
        bits=4 if key in ('play','pulse','degree','turn','hand','duration','gap','accent','response','relative') else 8
        if bits==4:
            assert a.min()>=0 and a.max()<16
            src=a.ravel()
            if src.size%2:
                src=np.append(src,0)
            packed=src[::2]|(src[1::2]<<4)
            assert np.array_equal(np.stack([packed&15,packed>>4],axis=1).ravel(),src)
        else:
            packed=a.ravel()
            assert packed.min()>=-128 and packed.max()<256 and (packed.min()>=0 or packed.max()<128)
        used[key]=len(packed)
        kind='int8_t' if packed.min()<0 else 'uint8_t'
        out.append('/* '+key+' ['+']['.join(map(str,a.shape))+'] '+str(bits)+' bits */')
        out.append('static const '+kind+' sg_nine_'+key+'[] = {')
        for i in range(0,len(packed),16):
            out.append('    '+','.join(map(str,packed[i:i+16]))+',')
        out.append('};')
    (PATH/'signe_nine_weights.h').write_text('\n'.join(out)+'\n')
    return used


if __name__=='__main__':
    with np.load(PATH/'_corpus.npz',allow_pickle=False) as f:
        corpus=dict(f)
    result={'revision':str(corpus['revision']),'unique':{k:int(corpus[k]) for k in ('songs','eligible','active','attacks')},
            'counts':corpus['counts'].tolist(),'names':NAMES.tolist(),'metrics':{}}
    model={'center':corpus['centers']}
    curves=[]
    for task in SHAPES:
        start=time.monotonic()
        tables,summary=run(task,corpus['weights'],curves)
        model.update(tables)
        result['metrics'][task]=summary
        print(task,'%.5f -> %.5f'%(summary['before'],summary['after']),np.round(summary['difference95'],5),
              '%.1fs'%(time.monotonic()-start),flush=True)
    result['bytes_by_table']=emit(model)
    result['bytes']=sum(result['bytes_by_table'].values())
    print(result['bytes'],'bytes')
    dump('summary.json',result)
    dump('model.json',{k:v.tolist() for k,v in model.items()})
    with (PATH/'curves.csv').open('w',newline='') as f:
        writer=csv.writer(f,lineterminator='\n')
        writer.writerow(['task','held_fold','stage','training_weighted','held_unweighted'])
        writer.writerows(curves)
