import os
import pandas as pd
from pandas.core import groupby
from pandas.core.algorithms import diff
#import networkx as nx
#import pyvis
import seaborn as sb
import argparse
import random
import matplotlib.pyplot as plt

def percentage_change(col1,col2, absolute=False):
    if absolute:
        return abs(((col2 - col1) / col1) * 100)
    return ((col2 - col1) / col1) * 100

def plot_comparison(data, name):
    ax = sb.barplot(data=data, ci=95, capsize=.15, errwidth=1)
    ax.set(xlabel='Configuration', ylabel='Difference (%) b/w '+str(name).replace("|", " and "))
    figure = plt.gcf()
    figure.set_size_inches(18, 6)
    #plt.xticks(rotation=45)
    plt.savefig('percentage_plot_'+str(name).replace('|',"_")+'.png', dpi=100, bbox_inches='tight')
    plt.clf()

def plot_scatter(values_df, alg1, alg2):
    multi_idx = values_df.columns
    for n in multi_idx.levels[0]:
        for a in multi_idx.levels[1]:
                data_n_a=values_df.xs((n,a),axis=1)
                sb.scatterplot(data=data_n_a, x=alg1, y=alg2)
                plt.title("Aggregated Throughput with N="+str(n)+", a="+str(a))
                min_value = data_n_a.min()
                max_value = data_n_a.max()
                plt.plot([min_value,max_value], [min_value,max_value], color='r')
                plt.savefig('scatter_'+str(alg1)+'_'+str(alg2)+'_'+str(n)+"_"+str(a)+'.png', dpi=100, bbox_inches='tight')
                plt.clf()

def plot_scatter_ns3_after(values_df, alg1, alg2):
    multi_idx = values_df.columns
    for algorithm in multi_idx.levels[0]:
        data_n_a=values_df.xs((algorithm),axis=1)
        sb.scatterplot(data=data_n_a, x=alg1, y=alg2)
        plt.title("Aggregated Throughput for Best Solution of "+str(algorithm))
        min_value = data_n_a.min()
        max_value = data_n_a.max()
        plt.plot([min_value.min(),max_value.max()], [min_value.min(),max_value.max()], color='r')
        plt.savefig('scatter_'+str(alg1)+'_'+str(alg2)+'_'+str(algorithm)+'.png', dpi=100, bbox_inches='tight')
        plt.clf()


def main():
    parser = argparse.ArgumentParser(description='Mobility Dataset Script')
    requiredArgs = parser.add_argument_group('required arguments')
    requiredArgs.add_argument('-f', '--filepath', action='store', default="executions/summary.txt", dest='filepath',
                        help='Directory that contains the dataset files.', required=True)
    parser.add_argument('-ns', '--nosim', action='store_true', default=False, dest='nosim',
                        help='Process results without simulation values (E-SIM).')
    parser.add_argument('-H', '--hybrid', action='store_true', default=False, dest='hybrid',
                        help='Process results of GRH-EXP-Hybrid values.')
    parser.add_argument('-a', '--absolute', action='store_true', default=False, dest='absolute',
                        help='Consider absolute difference between values.')
    args = parser.parse_args()

    df = pd.read_csv(args.filepath, header=None, sep=" ") 
    print(df)

    #pd.set_option("display.max_rows", None, "display.max_columns", None)

    for row in range(0,len(df)):
        if (df.at[row,2] == "(Partitioned)"):
            df.at[row,2] = df.at[row-1,2]

    ns3_df = df[df[1]=="NS3"]
    after_df = df[df[1]!="NS3"]

    print(after_df)

    after_df['round'] = pd.to_numeric(after_df[0].str.extract(r'(r.*\.)', expand=False).str.replace(".","").str.replace("r",""))
    after_df['n'] = pd.to_numeric(after_df[2].str.extract(r'(N=.*\,)', expand=False).str.replace("N=","").str.replace(",",""),downcast='integer')
    after_df['alpha'] = pd.to_numeric(after_df[2].str.extract(r'(Alpha=.*\))', expand=False).str.replace("Alpha=","").str.replace(")",""))
    after_df['output'] = "AFTER"
    after_df[1] = after_df[1].str.replace("GRH-EXP-HYBRID","GRH-HYBRID").str.replace("Baseline","BASE")
    after_df = after_df.rename(columns={1: "algorithm"})
    #df['round'] = df[0].str.replace(".","")

    ns3_df['round'] = pd.to_numeric(ns3_df[0].str.extract(r'_(r.*\.)', expand=False).str.replace(".","").str.replace("r",""))
    ns3_df['algorithm'] = ns3_df[0].str.extract(r'output_(.*)_r', expand=False).str.replace("N=","").str.replace(",","").str.replace("_","-").str.upper()
    ns3_df['output'] = "NS3"

    

    print(after_df)
    print(ns3_df)

    total_df = pd.concat([ns3_df,after_df])
    total_df = total_df.rename(columns={4: "Throughput"})
    print(total_df)
    #exit(0)


    #df.fillna('N/A', inplace=True)
    #time_df = df[df[3]=="Time"].pivot_table(index=['round'], columns=['n','alpha', 'algorithm'], values=4)
    print_df = total_df.pivot_table(index=['round'], columns=['output','algorithm'], values="Throughput")
    total_df = total_df.pivot_table(index=['round'], columns=['algorithm','output'], values="Throughput")
    print(print_df)
    #exit(0)

    #print(values_df.columns)

    plot_scatter_ns3_after(total_df,"NS3","AFTER")
    #total_df.to_csv('out.txt', index=True)
    exit(0)

    multi_idx = values_df.columns

    #for n in multi_idx.levels[0]:
    #    for a in multi_idx.levels[1]:
    #            data_n_a=values_df.xs((n,a),axis=1)
    #            sb.scatterplot(data=data_n_a, x="GRH-EXP", y="GRH-SIM")
    #            plt.title("Aggregated Throughput with N="+str(n)+", a="+str(a))
    #            min_value = data_n_a.min()
    #            max_value = data_n_a.max()
    #            plt.plot([min_value,max_value], [min_value,max_value], color='r')
    #            plt.savefig('scatter_grh_exp_grh_sim_'+str(n)+"_"+str(a)+'.png', dpi=100, bbox_inches='tight')
    #            plt.clf()

    diff_df = pd.DataFrame(columns=pd.MultiIndex.from_product(multi_idx.levels, names=multi_idx.names))

    for n in multi_idx.levels[0]:
        for a in multi_idx.levels[1]:
                if not args.nosim:
                     esim_values = values_df.xs((n,a), axis=1)['E-SIM']
                if args.hybrid:
                    grh_exp_hybrid_values = values_df.xs((n,a), axis=1)['GRH-EXP-HYBRID']
                grh_exp_values = values_df.xs((n,a), axis=1)['GRH-EXP']
                grh_sim_values = values_df.xs((n,a), axis=1)['GRH-SIM']
                if not args.nosim:
                    diff_df[(n,a,'GRH-SIM|E-SIM')] = percentage_change(grh_sim_values, esim_values, absolute=args.absolute)
                    diff_df[(n,a,'GRH-EXP|E-SIM')] = percentage_change(grh_exp_values, esim_values, absolute=args.absolute)
                diff_df[(n,a,'GRH-EXP|GRH-SIM')] = percentage_change(grh_exp_values, grh_sim_values, absolute=args.absolute)
                if args.hybrid:
                    diff_df[(n,a,'GRH-EXP-HYBRID|GRH-EXP')] = percentage_change( grh_exp_hybrid_values, grh_exp_values, absolute=args.absolute)
                    diff_df[(n,a,'GRH-EXP-HYBRID|GRH-SIM')] = percentage_change(grh_exp_hybrid_values, grh_sim_values, absolute=args.absolute)
                #diff_list.append({"n":n,"a":a,"alg":"GRH-SIM_v_E-SIM%", "%":percentage_change(grh_sim_values, esim_values)})
                #diff_list.append({"n":n,"a":a,"GRH-EXP_v_E-SIM%":percentage_change(grh_exp_values, esim_values)})
                #diff_list.append({"n":n,"a":a,"GRH-EXP_v_GRH-SIM%":percentage_change(grh_exp_values, grh_sim_values)})
    #diff_df = pd.DataFrame(diff_list)

    diff_df.drop(multi_idx.levels[-1], axis=1, level=2, inplace=True)

    time2 = df[df[3]=="Time"].rename(columns={4: "Time"})
    time2 = time2.drop(time2.columns[[0, 2, 3]], axis=1)
    time2['Config.'] = time2['n'].astype(str) + ", " + time2['alpha'].astype(str)
    #time2 = time2.set_index('round')
    time2 = time2.sort_values(["round","n","alpha"])
    print(time2)

    #time_df.columns = time_df.columns.droplevel('algorithm')
    #print(time_df.columns.to_flat_index())

    ax = sb.barplot(data=time2, x='Config.', y='Time', hue='algorithm', ci=95, capsize=.15, errwidth=1)
    ax.set(xlabel='Configuration', ylabel='Execution time in seconds')
    plt.legend(loc='center right')
    figure = plt.gcf()
    figure.set_size_inches(18, 6)
    #plt.xticks(rotation=45)
    plt.savefig('execution_times.png', dpi=100, bbox_inches='tight')
    plt.clf()

    values2 = df[df[3]=="Throughput"].rename(columns={4: "Throughput"})
    values2 = values2.drop(values2.columns[[0, 2, 3]], axis=1)
    values2['Config.'] = values2['n'].astype(str) + ", " + values2['alpha'].astype(str)
    values2 = values2.sort_values(["round","n","alpha"])
    print(values2)

    ax = sb.barplot(data=values2, x='Config.', y='Throughput', hue='algorithm', ci=95, capsize=.15, errwidth=1)
    ax.set(xlabel='Configuration', ylabel='Average Aggregated Throughput')
    plt.legend(loc='center right')
    figure = plt.gcf()
    figure.set_size_inches(18, 6)
    #plt.xticks(rotation=45)
    plt.savefig('avg_throughput.png', dpi=100, bbox_inches='tight')
    plt.clf()

    print(diff_df)

    if not args.nosim:
        plot_comparison(diff_df.xs(('GRH-SIM|E-SIM'), axis=1, level=2), 'GRH-SIM|E-SIM')
        plot_comparison(diff_df.xs(('GRH-EXP|E-SIM'), axis=1, level=2), 'GRH-EXP|E-SIM')
    if args.hybrid:
        plot_comparison(diff_df.xs(('GRH-EXP-HYBRID|GRH-EXP'), axis=1, level=2), 'GRH-EXP-HYBRID|GRH-EXP')
        plot_comparison(diff_df.xs(('GRH-EXP-HYBRID|GRH-SIM'), axis=1, level=2), 'GRH-EXP-HYBRID|GRH-SIM')
    plot_comparison(diff_df.xs(('GRH-EXP|GRH-SIM'), axis=1, level=2), 'GRH-EXP|GRH-SIM')
    



if __name__ == "__main__":
    main()
