import os
import argparse
import numpy as np
import scipy.stats
import seaborn as sb
import matplotlib.pyplot as plt
import pandas as pd
from collections import defaultdict

parser = argparse.ArgumentParser(description='Check if confidence interval in NSTA/MPD executions is below threshold')
requiredArgs = parser.add_argument_group('required arguments')
requiredArgs.add_argument('-d', '--directory', action='store', default="processed", dest='directory',
                    help='Directory that contains the  files.', required=True)
requiredArgs.add_argument('-p', '--proposal', action='store', default="", dest='proposal',
                    help='MPD or NSTA', required=True)
requiredArgs.add_argument('-r', '--runNumber', action='store', default=1, type=int, dest='run', required=True,
                    help='Number of the Run')
requiredArgs.add_argument('-c', '--minCI', action='store', default=1, type=float, dest='ci_threshold',
                    help='Confidence Interval Threshold.')
args = parser.parse_args()

def plot_scatter(dir, data, alg1, alg2, titleTxt, unit = ""):
    plt.figure(figsize=(4, 4), dpi=100)
    ax = sb.scatterplot(data=data, x=alg1, y=alg2)
    ax.set(xlabel="Seed", ylabel="Agg.Throughput")
    #min_value = data[[alg1, alg2]].min()
    #max_value = data[[alg1, alg2]].max()
    #plt.plot([min_value,max_value], [min_value,max_value], color='r')
    plt.savefig(str(dir)+'scatter_'+str(alg1)+'_'+str(alg2)+'_'+str(titleTxt)+'.pdf', dpi=100, bbox_inches='tight')
    plt.clf()

#Confidence considering Student's t-distribution
def mean_confidence_interval(data, confidence=0.95):
    a = 1.0 * np.array(data)
    n = len(a)
    m, se = np.mean(a), scipy.stats.sem(a) # mean, std_err
    h = se * scipy.stats.t.ppf((1 + confidence) / 2., n-1)
    return m, h

if args.ci_threshold < 0:
    print("Please provide a positive confidence interval threshold")
    exit(1)

if str(args.proposal) != "nsta" and str(args.proposal) != "mpd":
    print("Proposal not valid: "+ str(args.proposal))
    exit(1)

file_prefix = str(args.proposal) + "_result_r" + str(args.run) + "_s"

files = [filename for filename in os.listdir(args.directory) if filename.startswith(file_prefix)]

#values_list = []
t_values_dict = defaultdict(list)

for file_name in files:
    s = int(file_name[file_name.index("_s")+2:file_name.find(".", file_name.index("_s")+2)])
    
    with open(str(args.directory)+file_name) as file:
        lines = file.readlines()
        matched_lines = [line for line in lines if "Aggregated Throughput" in line]
        if (len(matched_lines) == 0):
            print("WARNING: Did not find aggregated throughput result in file",file_name, "- Skipping")
            continue
        agg_throughput_value = float(matched_lines[0][matched_lines[0].index("Aggregated Throughput:")+22:-1])
        #values_list.append(agg_throughput_value)
                
        t_values_dict["R"].append(s)
        t_values_dict["Throughput"].append(agg_throughput_value)
        #print("Reading", file_name, "Aggregated Throughput:", agg_throughput_value)

#mean, ci = mean_confidence_interval(values_list)
#print(len(values_list), "samples", "Mean:", mean, "+-", ci)

mean, ci = mean_confidence_interval(t_values_dict["Throughput"])
print(len(t_values_dict["Throughput"]), "samples", "Mean:", mean, "+-", ci)

df = pd.DataFrame.from_dict(t_values_dict)
plot_scatter(args.directory, df, "R", "Throughput", args.proposal)
if ci <= args.ci_threshold:
    print(str(args.proposal)," executions achieved confidence interval threshold")
    #df = pd.DataFrame.from_dict(t_values_dict)
    #plot_scatter(args.directory, df, "R", "Throughput", args.proposal)