import os
import argparse
import pandas as pd
import seaborn as sb
import matplotlib.pyplot as plt
import numpy as np
import scipy.stats
from sklearn.metrics import mean_squared_error
from collections import defaultdict


parser = argparse.ArgumentParser(description='Get ETX from file and put it on a topology file')
requiredArgs = parser.add_argument_group('required arguments')
requiredArgs.add_argument('-d', '--directory1', action='store', default="processed", dest='directory',
                    help='Directory that contains the  files.', required=True)
parser.add_argument('-n', '--numberOfFiles', action='store', default=1, type=int, dest='numberOfFiles',
                    help='Number of Files to process.')
parser.add_argument('-v', '--variation', action='store', default="alpha", dest='variation',
                    help='Whether the varying parameter is n, alpha or both')
args = parser.parse_args()

#exp_dict = {}
#sim_dict = {}
#hybrid_dict = {}
#ns3_exp_dict = {}
#ns3_sim_dict = {}
#ns3_hybrid_dict = {}
#ns3_base_dict = {}
#ns3_throughput_dict = {}
#ns3_fairness_dict = {}
exec_times = {}

t_increases_cases = defaultdict(list)

#Confidence considering Student's t-distribution
def mean_confidence_interval(data, confidence=0.95):
    a = 1.0 * np.array(data)
    n = len(a)
    m, se = np.mean(a), scipy.stats.sem(a) # mean, std_err
    h = se * scipy.stats.t.ppf((1 + confidence) / 2., n-1)
    return m, h

def histogram_plot(dir, type, data, x_axis):
    #sb.histplot(data=fairness_df, x=x_axis, binrange=(-1,1))
    limit = data[x_axis].abs().max()
    sb.histplot(data=data, x=x_axis, binrange=(-limit,limit))
    plt.savefig(str(dir)+str(type)+'_hist_'+str(x_axis)+'.pdf', dpi=100, bbox_inches='tight')
    plt.clf()

def plot_scatter(dir, data, alg1, alg2, titleTxt, unit = ""):
    plt.figure(figsize=(4, 4), dpi=100)
    ax = sb.scatterplot(data=data, x=alg1, y=alg2)
    ax.set(xlabel=alg1+unit, ylabel=alg2+unit)
    min_value = data[[alg1, alg2]].min()
    max_value = data[[alg1, alg2]].max()
    plt.plot([min_value,max_value], [min_value,max_value], color='r')
    plt.savefig(str(dir)+'scatter_'+str(alg1)+'_'+str(alg2)+'_'+str(titleTxt)+'.pdf', dpi=100, bbox_inches='tight')
    plt.clf()

def plot_scatter2(dir, data, alg1, alg2, titleTxt):
    plt.figure(figsize=(4, 4), dpi=100)
    scatter = sb.scatterplot(data=data, x=alg1, y=alg2)
    x_limit = data[alg1].abs().max()
    y_limit = data[alg2].abs().max()
    x_limit += x_limit * 5/100
    y_limit += y_limit * 5/100
    #min_value = data[[alg1, alg2]].min()
    #max_value = data[[alg1, alg2]].max()
    #plt.plot([min_value,max_value], [min_value,max_value], color='r')
    plt.axhline(y=0, color='r', linewidth=1)
    plt.axvline(x=0, color='r', linewidth=1)
    #plt.plot([-x_limit,0], [0,x_limit], color='r')
    scatter.set_xlim(left=-x_limit, right=x_limit)
    scatter.set_ylim(bottom=-y_limit, top=y_limit)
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

directory_f = str(args.directory)
if directory_f[-1] is not "/":
    directory_f = directory_f + "/"

times_dfs = {}
avg_throughputs = {}
#t_increases_cases = {}
f_increases_cases = {}

for folder in os.listdir(directory_f):

    exp_dict = {}
    sim_dict = {}
    hybrid_dict = {}
    ns3_exp_dict = {}
    ns3_sim_dict = {}
    ns3_hybrid_dict = {}
    ns3_base_dict = {}
    ns3_throughput_dict = {}
    ns3_fairness_dict = {}

    if "proposal-results-N-" not in folder or os.path.isfile(directory_f+folder):
        continue

    #n = int(folder[folder.index("N-")+2:folder.find("-", folder.index("N-")+2)])
    #alpha = float(folder[folder.index("a-")+2:])

    for i in range(1, args.numberOfFiles + 1):

        with open(directory_f+folder+"/"+"sim_results_r"+str(i)+".txt") as file:
            lines = file.readlines()
            exp_throughput_values = []
            exp_fairness_values = []
            sim_throughput_values = []
            sim_fairness_values = []
            sim_time = 0
            exp_time = 0
            hybrid_time = 0
            for line in lines:
                if "Heuristic Parameters:" in line:
                    n = int(line[line.index("N=")+2:line.find(",", line.index("N="))])
                    alpha = float(line[line.index("Alpha=")+6:])
                elif "CID" in line:
                #if "CID" in line:
                    #print(line[line.index("GRH-EXP=")+8:])
                    #print(line.index('|',3))
                    #n = int(line[line.index("N=")+2:line.find(" ", line.index("N="))])

                    exp_t = float(line[line.index("GRH-EXP=")+8:line.find(" ", line.index("GRH-EXP="))])
                    sim_t = float(line[line.index("GRH-SIM=")+8:line.find(" ", line.index("GRH-SIM="))])
                    sim_f = float(line[line.find("Fairness=", line.index("GRH-SIM="))+9:line.find(")", line.index("GRH-SIM="))])
                    exp_f = float(line[line.find("Fairness=", line.index("GRH-EXP="))+9:line.find(")", line.index("GRH-EXP="))])
                    exp_throughput_values.append(exp_t)
                    exp_fairness_values.append(exp_f)
                    sim_throughput_values.append(sim_t)
                    sim_fairness_values.append(sim_f)
                    #print("N:", n, "EXP_T:", exp_t, "SIM_T:", sim_t, "EXP_F", exp_f, "SIM_F", sim_f)
                    #exit(0)
                elif "Baseline" in line:
                    #Baseline Combination Heuristic Throughput: 131.444733 - Fairness: 0.228865 | Simulation Throughput: 93.850464 - Fairness: 0.226560
                    #print(line.find(" ", line.index("Heuristic Throughput: ")+22))
                    b_exp_t = float(line[line.index("Heuristic Throughput: ")+22:line.find(" ", line.index("Heuristic Throughput: ")+22)])
                    b_sim_t = float(line[line.index("Simulation Throughput: ")+23:line.find(" ", line.index("Simulation Throughput: ")+23)])
                    b_exp_f = float(line[line.find("Fairness: ", line.index("Heuristic Throughput: "))+10:line.find(" |", line.index("Heuristic Throughput: "))])
                    b_sim_f = float(line[line.find("Fairness: ", line.index("Simulation Throughput: "))+10:])
                    #print("Baseline EXP_T:",b_exp_t,"SIM_T:",b_sim_t,"EXP_F",b_exp_f,"SIM_F",b_sim_f)
                    #exit(0)
                    #sta_values_light.append(exp)
                    #sta_values_new.append(sim)
                elif "Time:" in line:
                    if "GRH-EXP-HYBRID" in line:
                        hybrid_time = float(line[line.index("Time: ")+6:line.find(" ", line.index("Time: ")+6)])
                    elif "GRH-EXP" in line:
                        exp_time = float(line[line.index("Time: ")+6:line.find(" ", line.index("Time: ")+6)])
                    elif "GRH-SIM" in line:
                        sim_time = float(line[line.index("Time: ")+6:line.find(" ", line.index("Time: ")+6)])

            exp_dict["R"+str(i)] = (exp_time, max(exp_throughput_values), max(exp_fairness_values), b_exp_t, b_exp_f)
            sim_dict["R"+str(i)] = (sim_time, max(sim_throughput_values), max(sim_fairness_values), b_sim_t, b_sim_f)
            hybrid_dict["R"+str(i)] = hybrid_time
            

        with open(directory_f+folder+"/"+"ns3_result_grh_exp_r"+str(i)+".txt") as file:
            lines = file.readlines()
            for line in lines:
                if "Aggregated Throughput:" in line:
                    ns3_exp_t = float(line[line.index("Aggregated Throughput:")+22:])
                elif "Fairness:" in line:
                    ns3_exp_f = float(line[line.index("Fairness: ")+10:])
                elif "Elapsed wall clock: " in line:
                    ns3_exp_time = float(line[line.index("Elapsed wall clock: ")+20:-2])
            ns3_exp_dict["R"+str(i)] = (ns3_exp_time,ns3_exp_t,ns3_exp_f)

        with open(directory_f+folder+"/"+"ns3_result_grh_sim_r"+str(i)+".txt") as file:
            lines = file.readlines()
            for line in lines:
                if "Aggregated Throughput:" in line:
                    ns3_sim_t = float(line[line.index("Aggregated Throughput:")+22:])
                elif "Fairness:" in line:
                    ns3_sim_f = float(line[line.index("Fairness: ")+10:])
                elif "Elapsed wall clock: " in line:
                    ns3_sim_time = float(line[line.index("Elapsed wall clock: ")+20:-2])
            ns3_sim_dict["R"+str(i)] = (ns3_sim_time,ns3_sim_t,ns3_sim_f)

        with open(directory_f+folder+"/"+"ns3_result_grh_hybrid_r"+str(i)+".txt") as file:
            lines = file.readlines()
            for line in lines:
                if "Aggregated Throughput:" in line:
                    ns3_hybrid_t = float(line[line.index("Aggregated Throughput:")+22:])
                elif "Fairness:" in line:
                    ns3_hybrid_f = float(line[line.index("Fairness: ")+10:])
                elif "Elapsed wall clock: " in line:
                    ns3_hybrid_time = float(line[line.index("Elapsed wall clock: ")+20:-2])
            ns3_hybrid_dict["R"+str(i)] = (ns3_hybrid_time,ns3_hybrid_t,ns3_hybrid_f)

        with open(directory_f+folder+"/"+"ns3_result_base_r"+str(i)+".txt") as file:
            lines = file.readlines()
            for line in lines:
                if "Aggregated Throughput:" in line:
                    ns3_base_t = float(line[line.index("Aggregated Throughput:")+22:])
                elif "Fairness:" in line:
                    ns3_base_f = float(line[line.index("Fairness: ")+10:])
                elif "Elapsed wall clock: " in line:
                    ns3_base_time = float(line[line.index("Elapsed wall clock: ")+20:-2])
            ns3_base_dict["R"+str(i)] = (ns3_base_time,ns3_base_t,ns3_base_f)

        ns3_throughput_dict["R"+str(i)] = (ns3_base_dict["R"+str(i)][1], ns3_exp_dict["R"+str(i)][1], ns3_sim_dict["R"+str(i)][1], ns3_hybrid_dict["R"+str(i)][1])
        ns3_fairness_dict["R"+str(i)] = (ns3_base_dict["R"+str(i)][2], ns3_exp_dict["R"+str(i)][2], ns3_sim_dict["R"+str(i)][2], ns3_hybrid_dict["R"+str(i)][2])
        #ns3_dict["R"+str(i)] = {}

        exec_times["R"+str(i)] = (exp_dict["R"+str(i)][0], sim_dict["R"+str(i)][0], hybrid_dict["R"+str(i)], ns3_base_dict["R"+str(i)][0], ns3_exp_dict["R"+str(i)][0], ns3_sim_dict["R"+str(i)][0], ns3_hybrid_dict["R"+str(i)][0])

    df = pd.DataFrame.from_dict(ns3_throughput_dict)
    df = df.T
    df = df.rename(columns={0:"NS3 Base",1:"NS3 Best EXP",2:"NS3 Best SIM", 3:"NS3 Best HYBRID"})
    df["EXP Increases?"] = df["NS3 Base"] < df["NS3 Best EXP"]
    df["SIM Increases?"] = df["NS3 Base"] < df["NS3 Best SIM"]
    df["HYBRID Increases?"] = df["NS3 Base"] < df["NS3 Best HYBRID"]
    df["Difference EXP - NS3"] = df["NS3 Best EXP"] - df["NS3 Base"] 
    df["Difference SIM - NS3"] = df["NS3 Best SIM"] - df["NS3 Base"] 
    df["Difference HYBRID - NS3"] = df["NS3 Best HYBRID"] - df["NS3 Base"] 
    print(df)
    print("Average Throughput - NS3 Base: {:.4f} NS3 Best EXP: {:.4f} NS3 Best SIM: {:.4f} NS3 Best HYBRID: {:.4f} ".format(df["NS3 Base"].mean(), df["NS3 Best EXP"].mean(), df["NS3 Best SIM"].mean(), df["NS3 Best HYBRID"].mean()))

    t_exp_increase_percentage = (df["EXP Increases?"].sum() / len(df) * 100)
    t_sim_increase_percentage = (df["SIM Increases?"].sum() / len(df) * 100)
    t_hybrid_increase_percentage = (df["HYBRID Increases?"].sum() / len(df) * 100)

    print(n,alpha,"Cases in which EXP increased Throughput compared to baseline: {percentage:.2f}%".format(percentage=t_exp_increase_percentage))
    print(n,alpha,"Cases in which SIM increased Throughput compared to baseline: {percentage:.2f}%".format(percentage=t_sim_increase_percentage))
    print(n,alpha,"Cases in which HYBRID increased Throughput compared to baseline: {percentage:.2f}%".format(percentage=t_hybrid_increase_percentage))

    avg_throughputs[(n,alpha)] = df[["NS3 Best EXP", "NS3 Best SIM", "NS3 Best HYBRID"]]
    #t_increases_cases[(n,alpha)] = df[["EXP Increases?", "SIM Increases?", "HYBRID Increases?"]]

    plot_scatter(directory_f+folder+"/", df, "NS3 Base", "NS3 Best EXP", "Aggregated Throughput", " (Mb/s)")
    plot_scatter(directory_f+folder+"/", df, "NS3 Base", "NS3 Best SIM", "Aggregated Throughput", " (Mb/s)")
    plot_scatter(directory_f+folder+"/", df, "NS3 Base", "NS3 Best HYBRID", "Aggregated Throughput", " (Mb/s)")

    histogram_plot(directory_f+folder+"/","throughput",df,"Difference SIM - NS3")
    histogram_plot(directory_f+folder+"/","throughput",df,"Difference EXP - NS3")
    histogram_plot(directory_f+folder+"/","throughput",df,"Difference HYBRID - NS3")

    #df.to_csv("result_throughput.csv", index=False)


    fairness_df = pd.DataFrame.from_dict(ns3_fairness_dict)
    fairness_df = fairness_df.T
    fairness_df = fairness_df.rename(columns={0:"NS3 Base", 1:"NS3 Best EXP", 2:"NS3 Best SIM", 3:"NS3 Best HYBRID"})
    fairness_df["EXP Increases?"] = fairness_df["NS3 Base"] < fairness_df["NS3 Best EXP"]
    fairness_df["SIM Increases?"] = fairness_df["NS3 Base"] < fairness_df["NS3 Best SIM"]
    fairness_df["HYBRID Increases?"] = fairness_df["NS3 Base"] < fairness_df["NS3 Best HYBRID"]
    fairness_df["Difference EXP - NS3"] = fairness_df["NS3 Best EXP"] - fairness_df["NS3 Base"] 
    fairness_df["Difference SIM - NS3"] = fairness_df["NS3 Best SIM"] - fairness_df["NS3 Base"] 
    fairness_df["Difference HYBRID - NS3"] = fairness_df["NS3 Best HYBRID"] - fairness_df["NS3 Base"]
    print(fairness_df)
    print("Average Fairness - NS3 Base: {:.4f} NS3 Best EXP: {:.4f} NS3 Best SIM: {:.4f} ".format(fairness_df["NS3 Base"].mean(), fairness_df["NS3 Best EXP"].mean(), fairness_df["NS3 Best SIM"].mean(), fairness_df["NS3 Best HYBRID"].mean()))

    f_exp_increase_percentage = (fairness_df["EXP Increases?"].sum() / len(fairness_df) * 100)
    f_sim_increase_percentage = (fairness_df["SIM Increases?"].sum() / len(fairness_df) * 100)
    f_hybrid_increase_percentage = (fairness_df["HYBRID Increases?"].sum() / len(fairness_df) * 100)

    #d[(n,alpha)] = (t_exp_increase_percentage, t_sim_increase_percentage, t_hybrid_increase_percentage, f_exp_increase_percentage, f_sim_increase_percentage, f_hybrid_increase_percentage)

    print(n,alpha,"Cases in which EXP increased Fairness compared to baseline: {percentage:.2f}%".format(percentage=(fairness_df["EXP Increases?"].sum() / len(fairness_df) * 100)))
    print(n,alpha,"Cases in which SIM increased Fairness compared to baseline: {percentage:.2f}%".format(percentage=(fairness_df["SIM Increases?"].sum() / len(fairness_df) * 100)))
    print(n,alpha,"Cases in which HYBRID increased Fairness compared to baseline: {percentage:.2f}%".format(percentage=(fairness_df["HYBRID Increases?"].sum() / len(fairness_df) * 100)))

    plot_scatter(directory_f+folder+"/", fairness_df, "NS3 Base", "NS3 Best EXP", "Fairness")
    plot_scatter(directory_f+folder+"/", fairness_df, "NS3 Base", "NS3 Best SIM", "Fairness")
    plot_scatter(directory_f+folder+"/", fairness_df, "NS3 Base", "NS3 Best HYBRID", "Fairness")

    histogram_plot(directory_f+folder+"/","fairness",fairness_df,"Difference SIM - NS3")
    histogram_plot(directory_f+folder+"/","fairness",fairness_df,"Difference EXP - NS3")
    histogram_plot(directory_f+folder+"/","fairness",fairness_df,"Difference HYBRID - NS3")

    #f_increases_cases[(n,alpha)] = fairness_df[["EXP Increases?", "SIM Increases?", "HYBRID Increases?"]]

    times = pd.DataFrame.from_dict(exec_times)
    times = times.T
    times = times.rename(columns={0:"GRH-EXP",1:"GRH-SIM",2:"GRH-HYBRID",3:"NS3 Baseline (1 S)", 4:"NS3 Best EXP (1 S)", 5: "NS3 Best SIM (1 S)", 6: "NS3 Best HYBRID (1 S)"})
    print(times)

    for i in range(1,len(df)+1):
        t_increases_cases["Throughput Increases?"].append(df.at["R"+str(i),"EXP Increases?"])
        t_increases_cases["Fairness Increases?"].append(fairness_df.at["R"+str(i),"EXP Increases?"])
        t_increases_cases["Execution Time"].append(times.at["R"+str(i),"GRH-EXP"])
        t_increases_cases["Algorithm"].append("EXP")

        t_increases_cases["Round"].append("R"+str(i))
        t_increases_cases["N"].append(n)
        t_increases_cases["Alpha"].append(alpha)

        t_increases_cases["Throughput Increases?"].append(df.at["R"+str(i),"SIM Increases?"])
        t_increases_cases["Fairness Increases?"].append(fairness_df.at["R"+str(i),"SIM Increases?"])
        t_increases_cases["Execution Time"].append(times.at["R"+str(i),"GRH-SIM"])
        t_increases_cases["Algorithm"].append("SIM")

        t_increases_cases["Round"].append("R"+str(i))
        t_increases_cases["N"].append(n)
        t_increases_cases["Alpha"].append(alpha)

        t_increases_cases["Throughput Increases?"].append(df.at["R"+str(i),"HYBRID Increases?"])
        t_increases_cases["Fairness Increases?"].append(fairness_df.at["R"+str(i),"HYBRID Increases?"])
        t_increases_cases["Execution Time"].append(times.at["R"+str(i),"GRH-HYBRID"])
        t_increases_cases["Algorithm"].append("HYBRID")

        t_increases_cases["Round"].append("R"+str(i))
        t_increases_cases["N"].append(n)
        t_increases_cases["Alpha"].append(alpha)

    #for v in t_increases_cases.values():
    #    print(len(v))

    #t_increases = pd.DataFrame.from_dict(t_increases_cases)

    #print(t_increases)

    d = pd.DataFrame()
    d["Throughput EXP Difference"] = df["Difference EXP - NS3"]
    d["Throughput SIM Difference"] = df["Difference SIM - NS3"]
    d["Throughput HYBRID Difference"] = df["Difference HYBRID - NS3"]
    d["Fairness EXP Difference"] = fairness_df["Difference EXP - NS3"]
    d["Fairness SIM Difference"] = fairness_df["Difference SIM - NS3"]
    d["Fairness HYBRID Difference"] = fairness_df["Difference HYBRID - NS3"]
    d["Throughput EXP Increases?"] = df["EXP Increases?"]
    d["Throughput SIM Increases?"] = df["SIM Increases?"]
    d["Throughput HYBRID Increases?"] = df["HYBRID Increases?"]
    d["Fairness EXP Increases?"] = fairness_df["EXP Increases?"]
    d["Fairness SIM Increases?"] = fairness_df["SIM Increases?"]
    d["Fairness HYBRID Increases?"] = fairness_df["HYBRID Increases?"]
    d["Both Increases EXP"] = d["Throughput EXP Increases?"] & d["Fairness EXP Increases?"]
    d["Both Increases SIM"] = d["Throughput SIM Increases?"] & d["Fairness SIM Increases?"]
    d["Both Increases HYBRID"] = d["Throughput HYBRID Increases?"] & d["Fairness HYBRID Increases?"]
    plot_scatter2(directory_f+folder+"/", d, "Fairness EXP Difference", "Throughput EXP Difference", "Diff_Comparison")
    plot_scatter2(directory_f+folder+"/", d, "Fairness SIM Difference", "Throughput SIM Difference", "Diff_Comparison")
    plot_scatter2(directory_f+folder+"/", d, "Fairness HYBRID Difference", "Throughput HYBRID Difference", "Diff_Comparison")
    print(d)
    print(n,alpha,"Cases in which EXP increased both Throughput and Fairness compared to baseline: {percentage:.2f}%".format(percentage=(d["Both Increases EXP"].sum() / len(d) * 100)))
    print(n,alpha,"Cases in which SIM increased both Throughput and Fairness compared to baseline: {percentage:.2f}%".format(percentage=(d["Both Increases SIM"].sum() / len(d) * 100)))
    print(n,alpha,"Cases in which HYBRID increased both Throughput and Fairness compared to baseline: {percentage:.2f}%".format(percentage=(d["Both Increases HYBRID"].sum() / len(d) * 100)))

    times = pd.DataFrame.from_dict(exec_times)
    times = times.T
    times = times.rename(columns={0:"GRH-EXP",1:"GRH-SIM",2:"GRH-HYBRID",3:"NS3 Baseline (1 S)", 4:"NS3 Best EXP (1 S)", 5: "NS3 Best SIM (1 S)", 6: "NS3 Best HYBRID (1 S)"})
    print(times)

    times_dfs[(n,alpha)] = times

    print("GRH Execution Times:")                      
    print("GRH-EXP - Mean: {:.4f} Min: {:.4f} Max: {:.4f} CI: +-{:.4f}".format(times["GRH-EXP"].mean(), times["GRH-EXP"].min(), times["GRH-EXP"].max(), mean_confidence_interval(times["GRH-EXP"])[1]))                                                                                          
    print("GRH-HYBRID - Mean: {:.4f} Min: {:.4f} Max: {:.4f} CI: +-{:.4f}".format(times["GRH-HYBRID"].mean(), times["GRH-HYBRID"].min(), times["GRH-HYBRID"].max(), mean_confidence_interval(times["GRH-HYBRID"])[1]))                                                                                          
    print("GRH-SIM - Mean: {:.4f} Min: {:.4f} Max: {:.4f} CI: +-{:.4f}".format(times["GRH-SIM"].mean(), times["GRH-SIM"].min(), times["GRH-SIM"].max(), mean_confidence_interval(times["GRH-SIM"])[1]))                                                                                          

    print("NS3 Execution Times:") 
    print("Baseline - Mean: {:.4f} Min: {:.4f} Max: {:.4f} CI: +-{:.4f}".format(times["NS3 Baseline (1 S)"].mean(), times["NS3 Baseline (1 S)"].min(), times["NS3 Baseline (1 S)"].max(), mean_confidence_interval(times["NS3 Baseline (1 S)"])[1]))
    print("Best EXP - Mean: {:.4f} Min: {:.4f} Max: {:.4f} CI: +-{:.4f}".format(times["NS3 Best EXP (1 S)"].mean(), times["NS3 Best EXP (1 S)"].min(), times["NS3 Best EXP (1 S)"].max(), mean_confidence_interval(times["NS3 Best EXP (1 S)"])[1]))
    print("Best SIM - Mean: {:.4f} Min: {:.4f} Max: {:.4f} CI: +-{:.4f}".format(times["NS3 Best SIM (1 S)"].mean(), times["NS3 Best SIM (1 S)"].min(), times["NS3 Best SIM (1 S)"].max(), mean_confidence_interval(times["NS3 Best SIM (1 S)"])[1]))
    print("Best HYBRID - Mean: {:.4f} Min: {:.4f} Max: {:.4f} CI: +-{:.4f}".format(times["NS3 Best HYBRID (1 S)"].mean(), times["NS3 Best HYBRID (1 S)"].min(), times["NS3 Best HYBRID (1 S)"].max(), mean_confidence_interval(times["NS3 Best HYBRID (1 S)"])[1]))


avgs = pd.concat(list(avg_throughputs.values()), keys=list(avg_throughputs.keys()), names=["N", "Alpha", "algorithm"],axis=1)

ax = sb.barplot(data=avgs, ci=95, capsize=.15, errwidth=1)
plt.legend(loc='center right')
figure = plt.gcf()
figure.set_size_inches(18, 6)
plt.savefig(directory_f+'avg_throughputs.png', dpi=100, bbox_inches='tight')
plt.clf()

t_increases = pd.DataFrame.from_dict(t_increases_cases)
#print(t_increases)

varying_parameter = None
if args.variation == "n":
    varying_parameter = "N"
elif args.variation == "alpha":
    varying_parameter = "Alpha"
elif args.variation == "both":
    varying_parameter = "N_Alpha"
    t_increases["N_Alpha"] = t_increases["N"].astype(str) + ', ' + t_increases["Alpha"].astype(str)

ax = sb.barplot(x=varying_parameter, y="Throughput Increases?", data=t_increases, hue="Algorithm", hue_order=["EXP", "HYBRID", "SIM"], ci=None, capsize=.15, errwidth=1)
ax.set(xlabel='Configuration', ylabel='Throughput Increase Cases')
plt.legend(loc='center right')
figure = plt.gcf()
figure.set_size_inches(18, 6)
#plt.xticks(rotation=45)
plt.savefig(directory_f+'t_increases_cases.png', dpi=100, bbox_inches='tight')
plt.clf()

ax = sb.barplot(x=varying_parameter, y="Fairness Increases?", data=t_increases, hue="Algorithm", hue_order=["EXP", "HYBRID", "SIM"], ci=None, capsize=.15, errwidth=1)
ax.set(xlabel='Configuration', ylabel='Fairness Increase Cases')
plt.legend(loc='center right')
figure = plt.gcf()
figure.set_size_inches(18, 6)
plt.savefig(directory_f+'f_increases_cases.png', dpi=100, bbox_inches='tight')
plt.clf()

ax = sb.barplot(x=varying_parameter, y="Execution Time", data=t_increases, hue="Algorithm", hue_order=["EXP", "HYBRID", "SIM"], ci=95, capsize=.15, errwidth=1)
ax.set(xlabel='Configuration', ylabel='Execution Time (s)')
plt.legend(loc='center right')
figure = plt.gcf()
figure.set_size_inches(18, 6)
plt.savefig(directory_f+'exec_times.png', dpi=100, bbox_inches='tight')
plt.clf()