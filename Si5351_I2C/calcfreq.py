f_target=7*(10**6)
xtal=27*(10**6)
VCO_MIN=600*(10**6)
VCO_MAX=900*(10**6)
d_min = 2*int(VCO_MIN/(2*f_target))
d_max = 2*int(VCO_MAX/(2*f_target))
#d that minimizes VCO remainder
min_error = min([(d*f_target)%xtal for d in range(d_min, d_max+1, 2)])

min_error=xtal
min_d=0
for d in range(d_min, d_max+1, 2):
    error=(d*f_target)%xtal
    if error<min_error:
        min_error=error
        min_d=d

#double in c
fb_div=(min_d*f_target)/xtal
#in order for quadrature to work, min_d can't exceed 127

#run continued fraction approximation
MAX_DENOMINATOR=2**20
b=0
c=1
a=int(fb_div)
frac=fb_div-a
count=0
if frac!=0:
    lower_n = 0
    lower_d = 1
    upper_n = 1
    upper_d = 1

    while True:
        count+=1
        mediant_n = lower_n + upper_n
        mediant_d = lower_d + upper_d

        if mediant_d>MAX_DENOMINATOR:
            break
        
        mediant = mediant_n/mediant_d

        if mediant<frac:
            lower_n = mediant_n
            lower_d = mediant_d
        else:
            upper_n = mediant_n
            upper_d = mediant_d
    
    lower = lower_n/lower_d
    upper = upper_n/upper_d
    #choose lowest error
    if (abs(lower-frac)<abs(upper-frac)):
        b=lower_n
        c=lower_d
    else:
        b=upper_n
        c=upper_d

fout_real = xtal*(a+b/c)/min_d
print(min_error, min_d, fb_div)
print(a, b, c, min_d)
print(f_target-fout_real)
print(count)
#now approximate fb_div with continued fractions
