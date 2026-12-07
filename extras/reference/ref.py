# Independent reference used by the check_*.py scripts: a port of the well-known jalaali-js
# algorithm (breaks table / 2820-year cycle), valid for Jalali years 1178..1633.
# It shares no code or rule with ZamanKit (which uses the 33-year cycle).
import datetime
breaks=[-61,9,38,199,426,686,756,818,1111,1181,1210,1635,2060,2097,2192,2262,2324,2394,2456,3178]
def jal_cal(jy):
    bl=len(breaks); gy=jy+621; leapJ=-14; jp=breaks[0]; jump=0
    for i in range(1,bl):
        jm=breaks[i]; jump=jm-jp
        if jy<jm: break
        leapJ+= (jump//33)*8 + (jump%33)//4
        jp=jm
    n=jy-jp
    leapJ+= (n//33)*8 + ((n%33)+3)//4
    if jump%33==4 and jump-n==4: leapJ+=1
    leapG=gy//4 - ((gy//100+1)*3)//4 - 150
    march=20+leapJ-leapG
    if jump-n<6: n=n-jump+((jump+4)//33)*33
    leap=((n+1)%33-1)%4
    if leap==-1: leap=4
    return leap,gy,march
def j_leap(jy): return jal_cal(jy)[0]==0
def j2g(jy,jm,jd):
    _,gy,march=jal_cal(jy)
    base=datetime.date(gy,3,march)
    off=(31*(jm-1)) if jm<=7 else (186+30*(jm-7))
    return base+datetime.timedelta(days=off+jd-1)
def g2j(d):
    jy=d.year-621
    for y in (jy-1,jy,jy+1):
        _,gy,march=jal_cal(y)
        s=datetime.date(gy,3,march)
        if s<=d:
            best=(y,s)
    y,s=best
    doy=(d-s).days
    if doy<186: return y,doy//31+1,doy%31+1
    return y,7+(doy-186)//30,(doy-186)%30+1
if __name__=="__main__":
    assert j2g(1403,1,1)==datetime.date(2024,3,20)
    assert j2g(1404,1,1)==datetime.date(2025,3,21)
    assert g2j(datetime.date(2024,2,29))==(1402,12,10)
    old=lambda y: ((y+38)*31)%128<31
    r33=lambda y: (8*y+29)%33<8
    for name,f in (("128-rule(old)",old),("33-rule",r33)):
        bad=[y for y in range(1300,1500) if f(y)!=j_leap(y)]
        print(name,"mismatching leap years in 1300..1499:",bad)
    print("ref leap 1395..1410:",[y for y in range(1395,1411) if j_leap(y)])
