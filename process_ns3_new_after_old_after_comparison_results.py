import argparse
import pandas as pd
import seaborn as sb
import matplotlib.pyplot as plt
import numpy as np
import scipy.stats
from sklearn.metrics import mean_squared_error

parser = argparse.ArgumentParser(description='Get ETX from file and put it on a topology file')
requiredArgs = parser.add_argument_group('required arguments')
requiredArgs.add_argument('-d', '--directory1', action='store', default="processed", dest='directory',
                    help='Directory that contains the  files.', required=True)
parser.add_argument('-n', '--numberOfFiles', action='store', default=1, type=int, dest='numberOfFiles',
                    help='Number of Files to process.')
args = parser.parse_args()

light_new_after_dict = {}
new_after_dict = {}
old_after_dict = {}
ns3_dict = {}

light_new_agg = []
new_after_agg = []
old_after_agg = []
ns3_agg = []

light_new_fair = []
new_after_fair = []
old_after_fair = []
ns3_fair = []

light_new_t = []
new_after_t = []
old_after_t = []
ns3_t = []

light_new_c = []
new_after_c = []
old_after_c = []

#Confidence considering Student's t-distribution
def mean_confidence_interval(data, confidence=0.95):
    a = 1.0 * np.array(data)
    n = len(a)
    m, se = np.mean(a), scipy.stats.sem(a) # mean, std_err
    h = se * scipy.stats.t.ppf((1 + confidence) / 2., n-1)
    return m, h

def plot_scatter(dir, data, alg1, alg2, titleTxt):
    plt.figure(figsize=(4, 4), dpi=100)
    sb.scatterplot(data=data, x=alg1, y=alg2)
    min_value = data.min()
    max_value = data.max()
    plt.plot([min_value,max_value], [min_value,max_value], color='r')
    plt.savefig(str(dir)+'scatter_'+str(alg1)+'_'+str(alg2)+'_'+str(titleTxt)+'.pdf', dpi=100, bbox_inches='tight')
    plt.clf()

def calculateJainFairness(throughputList):
    throughputSum = 0
    sumOfSquaredThroughputs = 0
    for j in range(0, len(throughputList)):
        x_i = throughputList[j]
        throughputSum += x_i
        sumOfSquaredThroughputs += x_i * x_i
    return (throughputSum * throughputSum) / (len(throughputList) * sumOfSquaredThroughputs)


for i in range(1, args.numberOfFiles + 1):
    with open(str(args.directory)+"new_after_results_r"+str(i)+".txt") as file:
        lines = file.readlines()
        sta_values_light = []
        sta_values_new = []
        sim_time = 0
        exp_time = 0
        for line in lines:
            if "->" in line:
                src = int(line[:line.index(' ')])
                dst = int(line[line.index('-> ')+3:line.index('|')])
                #print(line[line.index("GRH-EXP=")+8:])
                #print(line.index('|',3))
                exp = float(line[line.index("GRH-EXP=")+8:line.find(" ", line.index("GRH-EXP="))])
                sim = float(line[line.index("GRH-SIM=")+8:line.find(" ", line.index("GRH-SIM="))])
                #print(src, dst, "EXP:", exp, "SIM", sim)
                #exit(0)
                sta_values_light.append(exp)
                sta_values_new.append(sim)
            elif "Simulation Time:" in line:
                sim_time = float(line[line.index("Simulation Time:")+16:])
            elif "Heuristic Time:" in line:
                exp_time = float(line[line.index("Heuristic Time:")+15:])
        light_new_after_dict["R"+str(i)] = (exp_time,sta_values_light)
        new_after_dict["R"+str(i)] = (sim_time,sta_values_new)

    with open(str(args.directory)+"old_after_results_r"+str(i)+".txt") as file:
        lines = file.readlines()
        sta_values_old = []
        sim_time = 0
        for line in lines:
            if "->" in line:
                src = int(line[:line.index(' ')])
                dst = int(line[line.index('-> ')+3:line.index('|')])
                sim = float(line[line.index("GRH-SIM=")+8:line.find(" ", line.index("GRH-SIM="))])
                sta_values_old.append(sim)
            elif "Simulation Time:" in line:
                sim_time = float(line[line.index("Simulation Time:")+16:])
        old_after_dict["R"+str(i)] = (sim_time,sta_values_old)

    with open(str(args.directory)+"ns3_result_base_r"+str(i)+".txt") as file:
        lines = file.readlines()
        sta_values_ns3 = []
        ns3_time = 0
        for line in lines:
            if "Flow " in line and "Mbps" in line:
                src = int(line[line.index('Flow ')+4:line.index(':')])
                ns3 = float(line[line.index(':')+1:line.index('Mbps')])
                sta_values_ns3.append(ns3)
            elif "Elapsed wall clock: " in line:
                ns3_time = float(line[line.index("Elapsed wall clock: ")+20:-2])
        ns3_dict["R"+str(i)] = (ns3_time,sta_values_ns3)

    x = pd.Series(ns3_dict["R"+str(i)][1])
    l = pd.Series(light_new_after_dict["R"+str(i)][1])
    y = pd.Series(new_after_dict["R"+str(i)][1])
    z = pd.Series(old_after_dict["R"+str(i)][1])

    ns3_agg.append(x.sum())
    light_new_agg.append(l.sum())
    new_after_agg.append(y.sum())
    old_after_agg.append(z.sum())

    ns3_t.append(ns3_dict["R"+str(i)][0])
    light_new_t.append(light_new_after_dict["R"+str(i)][0])
    new_after_t.append(new_after_dict["R"+str(i)][0])
    old_after_t.append(old_after_dict["R"+str(i)][0])

    ns3_fair.append(calculateJainFairness(ns3_dict["R"+str(i)][1]))
    light_new_fair.append(calculateJainFairness(light_new_after_dict["R"+str(i)][1]))
    new_after_fair.append(calculateJainFairness(new_after_dict["R"+str(i)][1]))
    old_after_fair.append(calculateJainFairness(old_after_dict["R"+str(i)][1]))

    print("R" + str(i) + " Fairness NS3:", calculateJainFairness(ns3_dict["R"+str(i)][1]))
    print("R" + str(i) + " Fairness Light After:", calculateJainFairness(light_new_after_dict["R"+str(i)][1]))
    print("R" + str(i) + " Fairness New After:", calculateJainFairness(new_after_dict["R"+str(i)][1]))
    print("R" + str(i) + " Fairness Old After:", calculateJainFairness(old_after_dict["R"+str(i)][1]))

    #light_new_c.append(x.corr(l))
    #new_after_c.append(x.corr(y))
    #old_after_c.append(x.corr(z))

    #print("R" + str(i) + " Correlation NS3 - Light After:", x.corr(l))
    #print("R" + str(i) + " Correlation NS3 - New After:", x.corr(y))
    #print("R" + str(i) + " Correlation NS3 - Old After:", x.corr(z))

x = pd.Series(ns3_agg)
l = pd.Series(light_new_agg)
y = pd.Series(new_after_agg)
z = pd.Series(old_after_agg)

df_agg = pd.concat([x, l, y, z], axis=1).rename(columns={0:"NS3",1:"E-AFTER",2:"SE-AFTER",3:"MAPE"})

x_f = pd.Series(ns3_fair)
l_f = pd.Series(light_new_fair)
y_f = pd.Series(new_after_fair)
z_f = pd.Series(old_after_fair)

df_fair = pd.concat([x_f, l_f, y_f, z_f], axis=1).rename(columns={0:"NS3",1:"E-AFTER",2:"SE-AFTER",3:"MAPE"})

print("\nSummary:")
#print(scipy.stats.t.interval(alpha=0.95, df=len(ns3_t)-1, loc=np.mean(ns3_t), scale=scipy.stats.sem(ns3_t)) )
#print(mean_confidence_interval(ns3_t))
print("NS3 Average Execution Time:",pd.Series(ns3_t).mean(), "Min:", pd.Series(ns3_t).min() ,"Max:", pd.Series(ns3_t).max(), "CI: +-", mean_confidence_interval(ns3_t)[1])
print("Light After Average Execution Time:",pd.Series(light_new_t).mean(), "Min:", pd.Series(light_new_t).min() ,"Max:", pd.Series(light_new_t).max(), "CI: +-", mean_confidence_interval(light_new_t)[1])
print("New After Average Execution Time:",pd.Series(new_after_t).mean(), "Min:", pd.Series(new_after_t).min() ,"Max:", pd.Series(new_after_t).max(), "CI: +-", mean_confidence_interval(new_after_t)[1])
print("Old After Average Execution Time:",pd.Series(old_after_t).mean(), "Min:", pd.Series(old_after_t).min() ,"Max:", pd.Series(old_after_t).max(), "CI: +-", mean_confidence_interval(old_after_t)[1])

#print(df)

#print(pd.Series(light_new_t).min())
#print(pd.Series(light_new_t).max())

ns3_all_sta = sum(((ns3_dict["R"+str(n)][1]) for n in range(1, args.numberOfFiles+1)), [])
light_after_all_sta = sum(((light_new_after_dict["R"+str(n)][1]) for n in range(1, args.numberOfFiles+1)), [])
new_after_all_sta = sum(((new_after_dict["R"+str(n)][1]) for n in range(1, args.numberOfFiles+1)), [])
old_after_all_sta = sum(((old_after_dict["R"+str(n)][1]) for n in range(1, args.numberOfFiles+1)), [])

ns3_sta_series_all = pd.Series(ns3_all_sta)
light_new_after_sta_series_all = pd.Series(light_after_all_sta)
new_after_sta_series_all = pd.Series(new_after_all_sta)
old_after_sta_series_all = pd.Series(old_after_all_sta)

print("Each STA Throughput NS3 - Light After Correlation:", ns3_sta_series_all.corr(light_new_after_sta_series_all))
print("Each STA Throughput NS3 - New After Correlation:", ns3_sta_series_all.corr(new_after_sta_series_all))
print("Each STA Throughput NS3 - Old After Correlation:", ns3_sta_series_all.corr(old_after_sta_series_all))

print("RMSE Each STA Throughput NS3 - Light After", mean_squared_error(ns3_all_sta, light_after_all_sta, squared=False))
print("RMSE Each STA Throughput NS3 - New After", mean_squared_error(ns3_all_sta, new_after_all_sta, squared=False))
print("RMSE Each STA Throughput NS3 - Old After", mean_squared_error(ns3_all_sta, old_after_all_sta, squared=False))

print("\nAggregated Throughput and Fairness:")

plot_scatter(args.directory, df_agg, "NS3", "E-AFTER", "Aggregated Throughput")
plot_scatter(args.directory, df_agg, "NS3", "SE-AFTER", "Aggregated Throughput")
plot_scatter(args.directory, df_agg, "NS3", "MAPE", "Aggregated Throughput")

plot_scatter(args.directory, df_fair, "NS3", "E-AFTER", "Fairness")
plot_scatter(args.directory, df_fair, "NS3", "SE-AFTER", "Fairness")
plot_scatter(args.directory, df_fair, "NS3", "MAPE", "Fairness")

#print("Light After Average Correlation:",pd.Series(light_new_c).mean())
#print("New After Average Correlation:",pd.Series(new_after_c).mean())
#print("Old After Average Correlation:",pd.Series(old_after_c).mean())

if len(df_agg.index) > 1:
    print("Aggregated throughput correlation NS3 - Light After:", x.corr(l))
    print("Aggregated throughput correlation NS3 - New After:", x.corr(y))
    print("Aggregated throughput correlation NS3 - Old After:", x.corr(z))

    print("RMSE Aggregated Throughput NS3 - Light After", mean_squared_error(ns3_agg, light_new_agg, squared=False))
    print("RMSE Aggregated Throughput NS3 - New After", mean_squared_error(ns3_agg, new_after_agg, squared=False))
    print("RMSE Aggregated Throughput NS3 - Old After", mean_squared_error(ns3_agg, old_after_agg, squared=False))

    print("Fairness correlation NS3 - Light After:", x_f.corr(l_f))
    print("Fairness correlation NS3 - New After:", x_f.corr(y_f))
    print("Fairness correlation NS3 - Old After:", x_f.corr(z_f))

    print("RMSE Fairness NS3 - Light After", mean_squared_error(ns3_fair, light_new_fair, squared=False))
    print("RMSE Fairness NS3 - New After", mean_squared_error(ns3_fair, new_after_fair, squared=False))
    print("RMSE Fairness NS3 - Old After", mean_squared_error(ns3_fair, old_after_fair, squared=False))

#print(light_new_after_dict)
#print(new_after_dict)
#print(old_after_dict)
#print(ns3_dict)