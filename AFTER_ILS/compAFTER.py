import sys, numpy, scipy.stats

refDir= "recAFTER/Random6/"


nInst=3000
nSource=6


#Compara AFTER com AFTER-MFR
f = open(refDir+"results/comp.txt","w")
ssim_instA =[]
ssim_instB =[]
rate_instA =[]
rate_instB =[]
rate_after =[]
rate_after_mfr =[]


inv_after=0
inv_after_mfr=0

ratio_after=[]
ratio_after_mfr=[]

flow_instA =[]
flow_instB =[]

c=0


fRef = refDir+"results/ssim.txt"
ref_arquivo = open(fRef,"r")
		
	
for linha in ref_arquivo:
	valores = linha.split()
	ssim_instA.append(int(valores[0]))
	ssim_instB.append(int(valores[0]))
ref_arquivo.close()
		
fRef = refDir+"results/rate.txt"
ref_arquivo = open(fRef,"r")
		
		
for linha in ref_arquivo:
	valores = linha.split()
	rate_instA.append(float(valores[2]))
	rate_instB.append(float(valores[2]))
	flow_instA.append(int(valores[1]))
	flow_instB.append(int(valores[1]))
		
ref_arquivo.close()
		
fRef = refDir+"results/after.txt"
ref_arquivo = open(fRef,"r")
		
		
for linha in ref_arquivo:
	valores = linha.split()
	rate_after.append(float(valores[3]))
		
ref_arquivo.close()
		
fRef = refDir+"results/after-mfr.txt"
ref_arquivo = open(fRef,"r")
		
	
for linha in ref_arquivo:
	valores = linha.split()
	rate_after_mfr.append(float(valores[3]))
	
ref_arquivo.close()
		

for instA in range (0,nInst):
	#print flow_instA[instA],ssim_instA[instA]
	for instB in range (0,nInst):
		
		if (flow_instA[instA]==flow_instB[instB] or flow_instA[instA]+3==flow_instB[instB])  and instA<>instB:#and (ssim_instA[instA]<100 or ssim_instB[instB]<100):	
			#print rate_instA[instA],rate_instB[instB], rate_after[instA],rate_after[instB], rate_after_mfr[instA],rate_after_mfr[instB]
			#print flow_instA[instA], flow_instB[instB]
			
			c=c+1
			if  (ssim_instA[instA]>ssim_instB[instB] and rate_after[instA]<rate_after[instB]) or (ssim_instA[instA]<ssim_instB[instB] and rate_after[instA]>rate_after[instB]):# or (ssim_instA[instA]==ssim_instB[instB] and rate_after[instA]<>rate_after[instB]) or (ssim_instA[instA]<>ssim_instB[instB] and rate_after[instA]==rate_after[instB]):
				#print "inversion after"
				inv_after=inv_after+1
				#print ssim_instA[instA],ssim_instB[instB], rate_after[instA],rate_after[instB]
			
			else:
				
				#print "ratio after", rate_instA[instA]/rate_after[instA] , rate_instB[instB]/rate_after[instB]
				ratio_after.append(rate_after[instA]/rate_instA[instA])
				ratio_after.append(rate_after[instB]/rate_instB[instB])
			
			
			if  (ssim_instA[instA]>ssim_instB[instB] and rate_after_mfr[instA]<rate_after_mfr[instB]) or (ssim_instA[instA]<ssim_instB[instB] and rate_after_mfr[instA]>rate_after_mfr[instB]):# or (ssim_instA[instA]==ssim_instB[instB] and rate_after_mfr[instA]<>rate_after_mfr[instB]) or (ssim_instA[instA]<>ssim_instB[instB] and rate_after_mfr[instA]==rate_after_mfr[instB]):
				#print "inversion after-mfr"
				inv_after_mfr=inv_after_mfr+1
				#print ssim_instA[instA],ssim_instB[instB], rate_after_mfr[instA],rate_after_mfr[instB]
			
			else:
					
				#print "ratio after-mfr", rate_instA[instA]/rate_after_mfr[instA] , rate_instA[instB]/rate_after_mfr[instB]
				ratio_after_mfr.append(rate_after_mfr[instA]/rate_instA[instA])
				ratio_after_mfr.append(rate_after_mfr[instB]/rate_instA[instB])
			

	
print "inversion:", float(inv_after)/c, float(inv_after_mfr)/c


print "ratio:", numpy.mean(ratio_after), numpy.std(ratio_after) , numpy.mean(ratio_after_mfr), numpy.std(ratio_after_mfr)
print "correlation rate:", scipy.stats.pearsonr(rate_after, rate_instA), scipy.stats.pearsonr(rate_after_mfr, rate_instA)
#print "correlation ssim:", scipy.stats.pearsonr(rate_after, ssim_instA), scipy.stats.pearsonr(rate_after_mfr, ssim_instA)
		#f.write(str(int(100*sumVal/c))+"\n")
			
		
		

f.close()






