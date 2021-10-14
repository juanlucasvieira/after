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

def percentage_change(col1,col2):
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
    args = parser.parse_args()

    df = pd.read_csv(args.filepath, header=None, sep=" ") 
    print(df)

    #pd.set_option("display.max_rows", None, "display.max_columns", None)

    for row in range(0,len(df)):
        if (df.at[row,2] == "(Partitioned)"):
            df.at[row,2] = df.at[row-1,2]

    df = df[df[1]!="Difference(%)"]

    print(df)

    df['round'] = pd.to_numeric(df[0].str.extract(r'(r.*\.)', expand=False).str.replace(".","").str.replace("r",""))
    df['n'] = pd.to_numeric(df[2].str.extract(r'(N=.*\,)', expand=False).str.replace("N=","").str.replace(",",""),downcast='integer')
    df['alpha'] = pd.to_numeric(df[2].str.extract(r'(Alpha=.*\))', expand=False).str.replace("Alpha=","").str.replace(")",""))
    #df['round'] = df[0].str.replace(".","")
    print(df)

    df = df.rename(columns={1: "algorithm"})

    #df.fillna('N/A', inplace=True)
    time_df = df[df[3]=="Time"].pivot_table(index=['round'], columns=['n','alpha', 'algorithm'], values=4)
    values_df = df[df[3]=="Throughput"].pivot_table(index=['round'], columns=['n','alpha', 'algorithm'], values=4)
    print(df)
    print(time_df)
    print(values_df)

    #print(values_df.columns)

    multi_idx = values_df.columns

    #multi_idx.levels[-1] = ["aux"]
    #multi_idx.names[-1] = ["comparison"]

    diff_df = pd.DataFrame(columns=pd.MultiIndex.from_product(multi_idx.levels, names=multi_idx.names))

    for n in multi_idx.levels[0]:
        for a in multi_idx.levels[1]:
                esim_values = values_df.xs((n,a), axis=1)['E-SIM']
                grh_exp_values = values_df.xs((n,a), axis=1)['GRH-EXP']
                grh_sim_values = values_df.xs((n,a), axis=1)['GRH-SIM']
                percentage_change(grh_sim_values, esim_values)
                percentage_change(grh_exp_values, esim_values)
                percentage_change(grh_exp_values, grh_sim_values)
                diff_df[(n,a,'GRH-SIM|E-SIM')] = percentage_change(grh_sim_values, esim_values)
                diff_df[(n,a,'GRH-EXP|E-SIM')] = percentage_change(grh_exp_values, esim_values)
                diff_df[(n,a,'GRH-EXP|GRH-SIM')] = percentage_change(grh_exp_values, grh_sim_values)
                #diff_list.append({"n":n,"a":a,"alg":"GRH-SIM_v_E-SIM%", "%":percentage_change(grh_sim_values, esim_values)})
                #diff_list.append({"n":n,"a":a,"GRH-EXP_v_E-SIM%":percentage_change(grh_exp_values, esim_values)})
                #diff_list.append({"n":n,"a":a,"GRH-EXP_v_GRH-SIM%":percentage_change(grh_exp_values, grh_sim_values)})
    #diff_df = pd.DataFrame(diff_list)

    diff_df.drop(multi_idx.levels[-1], axis=1, level=2, inplace=True)

    time2 = df[df[3]=="Time"].rename(columns={4: "Time"})
    time2 = time2.drop(time2.columns[[0, 2, 3]], axis=1)
    time2['Config.'] = time2['n'].astype(str) + ", " + time2['alpha'].astype(str)
    #time2 = time2.set_index('round')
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

    print(diff_df)

    plot_comparison(diff_df.xs(('GRH-SIM|E-SIM'), axis=1, level=2), 'GRH-SIM|E-SIM')
    plot_comparison(diff_df.xs(('GRH-EXP|E-SIM'), axis=1, level=2), 'GRH-EXP|E-SIM')
    plot_comparison(diff_df.xs(('GRH-EXP|GRH-SIM'), axis=1, level=2), 'GRH-EXP|GRH-SIM')
    exit(0)
    ax = sb.barplot(data=diff_df.xs(('GRH-SIM|E-SIM'), axis=1), ci=95, capsize=.15, errwidth=1)
    ax.set(xlabel='Configuration', ylabel='Difference b/w Heuristic and Exhaustive (%)')
    figure = plt.gcf()
    figure.set_size_inches(18, 6)
    #plt.xticks(rotation=45)
    plt.savefig('percentage_plot_new.png', dpi=100, bbox_inches='tight')
    plt.clf()

    exit(0)


    diff_df = pd.DataFrame(columns=pd.MultiIndex.from_product(multi_idx.levels[:-1], names=multi_idx.names[:-1]))
    #diff_df.columns = pd.MultiIndex.from_product(multi_idx.levels, names=multi_idx.names)

    esim_values = values_df.xs((10,0.1), axis=1)['E-SIM']
    grh_exp_values = values_df.xs((10,0.1), axis=1)['GRH-EXP']
    grh_sim_values = values_df.xs((10,0.1), axis=1)['GRH-SIM']

    exit(0)
    diff_df[(10,0.1,'GRH-SIM_v._E-SIM')] = percentage_change(grh_sim_values, esim_values)
    diff_df[(10,0.2,'GRH-SIM_v._E-SIM')] = percentage_change(grh_sim_values, esim_values)
    print(diff_df)
    #print(values_df.xs((10,0.1), axis=1)['E-SIM'])
    #print(values_df.iloc[:values_df.columns.get_level_values(2)=='E-SIM'])

    exit(0)

    df[0] = df[0].replace({r'(\r.*?)\.':r'(.*?)'}, regex=True, inplace=True)
    print(df)
    exit(0)

    n_values = []
    a_values = []
    round_values = []
    type_values = []
    for row in range(0,len(df)):
        fn = df.at[row,0]
        round = int(fn[fn.index("_r") + 2:fn.index(".txt")])
        round_values.append(round)
        if (df.at[row,2] != "(Partitioned)"):
            heuristic_config = df.at[row,2]
            n = int(heuristic_config[heuristic_config.index("N=")+2:heuristic_config.index(",")])
            a = float(heuristic_config[heuristic_config.index("Alpha=")+6:heuristic_config.index(")")])
            #a = str(heuristic_config[heuristic_config.index("Alpha=")+6:heuristic_config.index(")")])
            n_values.append(n)
            n_values.append(n)
            a_values.append(a)
            a_values.append(a)
            #df[row,'N'] = n
            df.at[row-1,1] = heuristic_config + str("V")
            df.at[row,1] = heuristic_config + str("%")
            type_values.append("%")
        else:
            type_values.append("V")

    df['n'] = n_values
    df['alpha'] = a_values
    df['round'] = round_values
    df['type'] = type_values
    print(df)

    values_df = df.loc[(df['type'] == 'V')].copy()
    percentages_df = df.loc[(df['type'] == '%')].copy()
    print(values_df)
    print(percentages_df)

    #values_df = values_df.pivot_table(index=['round'], columns=['n','alpha'], values=2)
    values_df = values_df.pivot_table(index=['round'], columns=['n','alpha'], values=2)
    values_df = values_df.transpose()
    values_df['Variance'] = values_df.var(axis=1)
    percentages_df = percentages_df.pivot_table(index=['round'], columns=['n','alpha'], values=2)
    #values_df = values_df.transpose()
    percentages_df = percentages_df.transpose()
    print(values_df)
    print(percentages_df)

    #exit(0)
    #df = df.pivot_table(index=0, columns=1, values=2)
    #df = df.pivot_table(index=['round'], columns=['n','alpha'], values=2)
    #df = df.pivot_table(index=['n','alpha'], columns=1, values=2)
    #print(df)
    #df = df.transpose()
    #df = df.drop(1)
    #print(df)

    #percentages_df = df[df.index.str.contains('%')].copy()

    #values_df = df[df.index.str.contains('V')].copy()
    #values_df['Variance'] = values_df.var(axis=1)
    #print(percentages_df)
    #print(values_df.dropna())

    
    ax = sb.barplot(data=percentages_df.transpose(), ci=95, capsize=.15, errwidth=1)
    ax.set(xlabel='Configuration', ylabel='Difference b/w Heuristic and Exhaustive (%)')
    figure = plt.gcf()
    figure.set_size_inches(18, 6)
    #plt.xticks(rotation=45)
    plt.savefig('percentage_plot.png', dpi=100, bbox_inches='tight')
    plt.clf()

    print(values_df[['Variance']])
    ax = sb.barplot(data=values_df[['Variance']].transpose() , ci=95, capsize=.15, errwidth=1)
    ax.set(xlabel='Configuration', ylabel='Variance of 10 executions')
    figure = plt.gcf()
    figure.set_size_inches(18, 6)
    #plt.xticks(rotation=45)
    plt.savefig('variance_plot.png', dpi=100, bbox_inches='tight')
    plt.clf()



if __name__ == "__main__":
    main()
