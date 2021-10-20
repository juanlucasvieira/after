import os
import pandas as pd
#import networkx as nx
#import pyvis
import seaborn as sb
import argparse
import random
import matplotlib.pyplot as plt

def main():
    parser = argparse.ArgumentParser(description='Mobility Dataset Script')
    requiredArgs = parser.add_argument_group('required arguments')
    requiredArgs.add_argument('-f', '--filepath', action='store', default="executions/summary.txt", dest='filepath',
                        help='Directory that contains the dataset files.', required=True)
    args = parser.parse_args()

    df = pd.read_csv(args.filepath, header=None, sep=" ") 
    print(df)

    #pd.set_option("display.max_rows", None, "display.max_columns", None)

    n_values = []
    a_values = []
    round_values = []
    type_values = []
    for row in range(0,len(df)):
        fn = df.at[row,0]
        round = int(fn[fn.index("_r") + 2:fn.index(".txt")])
        round_values.append(round)
        if (df.at[row,1] == "Percentage:"):
            heuristic_config = df.at[row-1,1]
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
