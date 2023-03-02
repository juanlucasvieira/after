import shutil
import os
import argparse
import math

#real_n = 5
#run = 1

def main():
    parser = argparse.ArgumentParser(description='Mobility Dataset Script')
    requiredArgs = parser.add_argument_group('required arguments')
    requiredArgs.add_argument('-d', '--directory', action='store', dest='directory',
                        help='Directory that contains the files.', required=True)
    requiredArgs.add_argument('-a', '--alpha', action='store', type=float, dest='alpha', required=True,
                        help='Alpha Value')
    requiredArgs.add_argument('-n', '--real_n', action='store', type=int, dest='real_n', required=True,
                        help='Real N Value')
    requiredArgs.add_argument('-r', '--run', action='store', type=int, dest='run', required=True ,
                        help='Run number')
    requiredArgs.add_argument('-t', '--time', action='store', type=float, dest='time', required=True ,
                        help='Time')
    args = parser.parse_args()

    best_exp = (0, 0)
    best_sim = (0, 0)

    line_storage = {}

    exp = -1
    sim = -1
    

    for i in range(1, args.real_n + 1):

        with open(str(args.directory)+"/results_r"+str(args.run)+"_n"+str(i)+".txt") as file:
            lines = file.readlines()
            #sim_time = 0
            #exp_time = 0
            #print(lines)
            start_storage = False
            for line in lines:
                #print(line)
                if "Generated combination:" in line:
                    start_storage = True

                if start_storage:
                    if i in line_storage:
                        line_storage[i].append(line)
                    else:
                        line_storage[i] = [line]

                if "N=1 CID" in line:
                    #src = int(line[:line.index(' ')])
                    #dst = int(line[line.index('-> ')+3:line.index('|')])
                    #print(line[line.index("GRH-EXP=")+8:])
                    #print(line.index('|',3))
                    exp = float(line[line.index("GRH-EXP=")+8:line.find(" ", line.index("GRH-EXP="))])
                    sim = float(line[line.index("GRH-SIM=")+8:line.find(" ", line.index("GRH-SIM="))])
                    #print(src, dst, "EXP:", exp, "SIM", sim)
                    #exit(0)
                    #int(exp)
                    if math.isnan(exp):
                        print("nan detected in new_expt_results_r"+str(i)+".txt")
                        exp = 0
                    #sta_values_light.append(exp)
                    #sta_values_new.append(sim)
                    break
                #elif "Simulation Time:" in line:
                #    sim_time = float(line[line.index("Simulation Time:")+16:])
                #elif "Heuristic Time:" in line:
                #    exp_time = float(line[line.index("Heuristic Time:")+15:])
            if exp > best_exp[1]:
                best_exp = (i, exp)
            if sim > best_sim[1]:
                best_sim = (i, sim)

    #print(line_storage)

    with open(str(args.directory)+"/sim_results_r"+str(args.run)+".txt",'w') as file:
        for i in range(1, args.real_n + 1):
            lines = line_storage[i]
            for line in lines:
                txt = line
                if "N=1" in txt:
                    txt = txt.replace("N=1", "N="+str(i))
                file.write(txt)
            file.write("GRH-SIM (N="+str(i)+",Alpha="+str(args.alpha)+") Time: "+str(args.time)+"\n")
            #file.write("GRH-EXP (N="+str(i)+",Alpha=0.0) Time: "+time


    src = str(args.directory)+'/'+'solution_r'+str(args.run)+'_n'+str(best_sim[0])+'.grh_sim'
    dst = str(args.directory)+'/'+'best_solution_r'+str(args.run)+'.grh_sim'
    shutil.copyfile(src, dst)

main()