import argparse
import pandas as pd
import seaborn as sb
import matplotlib.pyplot as plt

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

def plot_scatter(data, alg1, alg2):
    sb.scatterplot(data=data, x=alg1, y=alg2)
    min_value = data.min()
    max_value = data.max()
    plt.plot([min_value,max_value], [min_value,max_value], color='r')
    plt.savefig('scatter_'+str(alg1)+'_'+str(alg2)+'.png', dpi=100, bbox_inches='tight')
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

    print("R" + str(i) + " Fairness NS3:", calculateJainFairness(ns3_dict["R"+str(i)][1]))
    print("R" + str(i) + " Fairness Light After:", calculateJainFairness(light_new_after_dict["R"+str(i)][1]))
    print("R" + str(i) + " Fairness New After:", calculateJainFairness(new_after_dict["R"+str(i)][1]))
    print("R" + str(i) + " Fairness Old After:", calculateJainFairness(old_after_dict["R"+str(i)][1]))

    print("R" + str(i) + " Correlation NS3 - Light After:", x.corr(l))
    print("R" + str(i) + " Correlation NS3 - New After:", x.corr(y))
    print("R" + str(i) + " Correlation NS3 - Old After:", x.corr(z))

x = pd.Series(ns3_agg)
l = pd.Series(light_new_agg)
y = pd.Series(new_after_agg)
z = pd.Series(old_after_agg)

df = pd.concat([x, l, y, z], axis=1).rename(columns={0:"NS3",1:"Light After",2:"New After",3:"Old After"})

print(df)

plot_scatter(df, "NS3", "Light After")
plot_scatter(df, "NS3", "New After")
plot_scatter(df, "NS3", "Old After")

if len(df.index) > 1:
    print("Aggregated throughput correlation NS3 - Light After:", x.corr(l))
    print("Aggregated throughput correlation NS3 - New After:", x.corr(y))
    print("Aggregated throughput correlation NS3 - Old After:", x.corr(z))

print(light_new_after_dict)
print(new_after_dict)
print(old_after_dict)
print(ns3_dict)