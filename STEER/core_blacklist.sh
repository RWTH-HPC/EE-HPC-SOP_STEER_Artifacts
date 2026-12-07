#!/usr/bin/env zsh


list_id="$(scontrol -dd show job $SLURM_JOB_ID | grep "CPU_IDs" | awk -F' ' '{print $2}' | awk -F'=' '{print $2}')"

#echo "list_id:"
#echo "$list_id"

IFS="," read -ra arr <<< "$list_id"
#arr=(${(s/,/)list_id})
#echo "Arr $arr"
#arr=(0-2 6)
#for i in ${arr[@]}; do echo $i; done
white_list=()

for i in "${arr[@]}"; do
    #echo "i: $i"
    if [[ $i == *"-"* ]]; then
        read -ra ran <<< $i
        left=${i%-*}
        right=${i#*-}
        for j in $(seq $left $right); do
            white_list=("${white_list[@]}" $j)
        done
    else
        white_list=("${white_list[@]}" $i)
    fi
done
#echo "white_list:"
#for i in ${white_list[@]}; do echo $i; done

black_list=""

for i in {0..95}; do
        black_list+=$"$i,"
done

for i in ${white_list[@]}; do
    black_list=${black_list/"$i,"/}
done

black_list=${black_list%","}

#echo "black_list:"
echo $black_list

