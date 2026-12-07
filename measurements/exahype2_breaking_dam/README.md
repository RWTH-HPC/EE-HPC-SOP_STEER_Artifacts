# Information about ExaHyPE
* Version used: 22e6c45706629ad501dda47ca053a90fe18bf3cf
* Application used: Breaking Dam
* Build flags: Activated BLOCKSTRUCTURES, EXAHYPE and LOADBALANCING in cmake config
* Compiler: intel/2024a Toolchain
* Additional information: Added parallel region and MPI barrier in ExaHyPEMAIN.template.cpp to increase malleability

# Information about measurements
### Tool version: a8da68ca703793e7e5d9f02fac7f745ab39257fd
### Results achieved on CLAIX-2023 HPC
### Description of the measurement results:
* exahype_energy: Results of the *breaking_dam.xml* script. It shows the runtime and energy consumption achieved by different numbers of processes and threads used.
* exahype_energy_comp: Results of the *breaking_dam_comp.xml* script. It shows the runtime and energy consumption when using the tool with either the standard or aggregated load determination method.
* breaking_dam_multi_node2: Results of the *breaking_dam_multi_node2.xml* script. It shows the runtime and energy consumption achieved by different numbers of processes and threads used. In this case, two nodes were used.
* breaking_dam_multi_node4: Results of the *breaking_dam_multi_node2.xml* script. It shows the runtime and energy consumption achieved by different numbers of processes and threads used. In this case, four nodes were used.
* breaking_dam_multi_node6: Results of the *breaking_dam_multi_node2.xml* script. It shows the runtime and energy consumption achieved by different numbers of processes and threads used. In this case, six nodes were used.