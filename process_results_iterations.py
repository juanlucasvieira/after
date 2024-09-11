import os
import gc
import pandas as pd
import numpy as np
from pandas.core import groupby
from pandas.core.algorithms import diff
#import networkx as nx
#import pyvis
import seaborn as sb
import argparse
import random
import matplotlib.pyplot as plt
import time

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

def main():
    parser = argparse.ArgumentParser(description='Mobility Dataset Script')
    requiredArgs = parser.add_argument_group('required arguments')
    requiredArgs.add_argument('-f', '--filepath', action='store', default="executions/summary.txt", dest='filepath',
                        help='Directory that contains the dataset files.', required=True)
    parser.add_argument('-ns', '--nosim', action='store_true', default=False, dest='nosim',
                        help='Process results without simulation values (E-SIM).')
    parser.add_argument('-a', '--absolute', action='store_true', default=False, dest='absolute',
                        help='Consider absolute difference between values.')
    args = parser.parse_args()

    #df = pd.read_csv(args.filepath, header=None, sep=" ", nrows=500000) 
    df = pd.read_csv(args.filepath, header=None, sep=" ") 
    print(df)

    #df = df[:50000]

    #pd.set_option("display.max_rows", None, "display.max_columns", None)

    #print(df[0].str.extract(r'(r.*\.)', expand=False))
    #print(df[0].str.extract(r'(r.*\.)', expand=False).str.replace(".","").replace("r",""))
    
    start_time = time.time()
    extracted = df[0].str.extract(r'exec_(\d+)\_(\d+\.\d+)\_r(\d+)')
    extracted.rename(columns={0:"n", 1: "alpha", 2: "round"}, inplace=True)
    df = pd.concat([df,extracted], axis=1)
    del extracted
    df[["n", "alpha", "round"]] = df[["n", "alpha", "round"]].apply(pd.to_numeric)
    print("--- %s seconds ---" % (time.time() - start_time))
    print(df)

    print("GC Called!")
    gc.collect()

    df = df.drop(columns=[0])
    
    #df = df[(df["n"]==10) & (df["alpha"] == 0.1)]

    #df = df[((df["n"]==10)|(df["n"]==20))&(df["round"]<20)]

    df = df.rename(columns={4: "value"})
    df["value"] = pd.to_numeric(df["value"])
    print(df)

    bsf_df = df[df[3]=="BSF"].rename(columns={1: "iteration", 2: "algorithm"})
    bsf_df["iteration"] = pd.to_numeric(bsf_df["iteration"].str.replace("N=",""))
    bt_df = df[df[3]=="BT"].rename(columns={1: "algorithm"})
    bt_df = bt_df.drop(columns=[2,3])
    bsf_df = bsf_df.drop(columns=[3])

    bt_df.reset_index(inplace=True, drop=True)

    #bsf_df = bsf_df[(bsf_df["algorithm"] == "GRH-SIM")]
    #bt_df = bt_df[(bt_df["algorithm"] == "GRH-SIM")]

    del df

    gc.collect()

    print(bsf_df)
    print(bt_df)

    bsf_df["diffFromBest"] = np.nan
    if False:
        last_print = -1
        for row in range(0,len(bt_df)):
        #for row in range(0,2):

            r = bt_df.at[row,"round"]
            n = bt_df.at[row,"n"]
            a = bt_df.at[row,"alpha"]
            alg = bt_df.at[row,"algorithm"]
            val = bt_df.at[row,"value"]

            #print(bsf_df[(bsf_df["round"] == r) & (bsf_df["n"] == n) & (bsf_df["alpha"] == a) & (bsf_df["algorithm"] == alg)])
            aux = (((bsf_df[(bsf_df["round"] == r) & (bsf_df["n"] == n) & (bsf_df["alpha"] == a) & (bsf_df["algorithm"] == alg)]["value"] - val) / val) * 100)
            bsf_df["diffFromBest"].update(aux)
            del aux
            
            percentage = int((row/len(bt_df))*100)
            if percentage % 5 == 0 and (last_print < 0 or last_print != percentage):
            #if (last_print < 0 or last_print != percentage):
                print(percentage, end="%...", flush=True)
                last_print = percentage
                #gc.collect()
            #print(aux)
            #bsf_df["diffFromBest"] = (((bsf_df[(bsf_df["round"] == r) & (bsf_df["n"] == n) & (bsf_df["alpha"] == a) & (bsf_df["algorithm"] == alg)]["value"] - val) / val) * 100).dropna()
            #print(bsf_df[(bsf_df["round"] == r) & (bsf_df["n"] == n) & (bsf_df["alpha"] == a) & (bsf_df["algorithm"] == alg)])  
    elif False:
        for alg in bt_df["algorithm"].unique():
            aux1 = bsf_df[bsf_df["algorithm"] == alg]
            for a in bt_df["alpha"].unique():
                aux2 = aux1[aux1["alpha"] == a]
                for n in bt_df["n"].unique():
                    aux3 = aux2[aux2["n"] == n]
                    for r in bt_df["round"].unique():
                        aux4 = aux3[aux3["round"] == r]
                        bt_aux = bt_df[(bt_df["round"] == r) & (bt_df["n"] == n) & (bt_df["alpha"] == a) & (bt_df["algorithm"] == alg)]
                        #print(bt_aux)
                        val = bt_aux['value'].values[0]
                        #print(val)
                        aux5 = (((aux4["value"] - val) / val) * 100)
                        #print(aux5)
                        bsf_df["diffFromBest"].update(aux5)
                        #print(bsf_df)
                        #exit(0)
    else:
        for r in bt_df["round"].unique():
            aux1 = bsf_df[bsf_df["round"] == r]
            for n in bt_df["n"].unique():
                aux2 = aux1[aux1["n"] == n]
                for a in bt_df["alpha"].unique():
                    aux3 = aux2[aux2["alpha"] == a]
                    for alg in bt_df["algorithm"].unique():
                        aux4 = aux3[aux3["algorithm"] == alg]
                    
                        bt_aux = bt_df[(bt_df["round"] == r) & (bt_df["n"] == n) & (bt_df["alpha"] == a) & (bt_df["algorithm"] == alg)]
                        #print(bt_aux)
                        val = bt_aux['value'].values[0]
                        #print(val)
                        aux5 = (((aux4["value"] - val) / val) * 100)
                        #print(aux5)
                        bsf_df["diffFromBest"].update(aux5)
                        #print(bsf_df)
                        #exit(0)
    
    #bsf_df.drop(columns=[0, 3])
    print(bsf_df)
    #exit(0)


    #df.fillna('N/A', inplace=True)
    bsf_df = bsf_df.pivot_table(index=['iteration'], columns=['n','alpha', 'algorithm'], values="diffFromBest")
    print(bsf_df)

    multi_idx = bsf_df.columns

    for alg in multi_idx.levels[2]:
        
        data_n_a=bsf_df.xs((alg),axis=1,level=2)
        data_n_a.columns = [''.join(str(col)).strip() for col in data_n_a.columns.values]

        ax = sb.lineplot(data=data_n_a)
        ax.set(xlabel='Configuration', ylabel='Avg. difference from Best Throughput (%)')
        plt.gcf().set_size_inches(18, 6)
        plt.savefig('iterations_no_cut_'+str(alg)+'.png', dpi=100, bbox_inches='tight')
        plt.clf()

        ax = sb.lineplot(data=data_n_a)
        ax.set(xscale="symlog", xlabel='Configuration', ylabel='Avg. difference from Best Throughput (%)')
        plt.gcf().set_size_inches(18, 6)
        plt.savefig('iterations_no_cut_log_'+str(alg)+'.png', dpi=100, bbox_inches='tight')
        plt.clf()

        ax = sb.lineplot(data=data_n_a.dropna())
        ax.set(xscale="symlog", xlabel='Configuration', ylabel='Avg. difference from Best Throughput (%)')
        plt.gcf().set_size_inches(18, 6)
        plt.savefig('iterations_cut_log_'+str(alg)+'.png', dpi=100, bbox_inches='tight')
        plt.clf()

        ax = sb.lineplot(data=data_n_a.dropna())
        ax.set(xlabel='Configuration', ylabel='Avg. difference from Best Throughput (%)')
        plt.gcf().set_size_inches(18, 6)
        plt.savefig('iterations_cut_'+str(alg)+'.png', dpi=100, bbox_inches='tight')
        plt.clf()



if __name__ == "__main__":
    main()
