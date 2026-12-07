# Information about Vlasiator
* Version used: Something close to 0e3bb4753cc461e3aca0110e23d438b7f17841d2
* Compiler: intel/2024a Toolchain
* Additional information: The application was compiled using self-compiled programs. Therefore, the results may differ from those obtained using the available modules on CLAIX.

# Information about measurements
### Tool version: a8da68ca703793e7e5d9f02fac7f745ab39257fd
### Results achieved on CLAIX-2023 HPC
### Description of the measurement results:
* vlasiator_energy: Results of the *vlasiator_single_node.xml* script. It shows the runtime and energy consumption achieved by different numbers of processes and threads used. The size of the input deck was halved in each dimension to fit in one node.
* vlasiator_no_PA_energy: Results of the *vlasiator_single_node.xml* script. It shows the runtime and energy consumption achieved by different numbers of processes and threads used. The size of the input deck was halved in each dimension to fit in one node. This test used a version of the tool that does not use the Power Aware policy. 
* vlasiator_energy_comp: Results of the *vlasiator_single_node_comp.xml* script. It compares the runtime and energy consumption of different numbers of processes and threads in two versions of the tool. The size of the input deck was halved in each dimension to fit in one node.
* vlasiator_energy_multi_node2: Results of the *vlasiator_energy_multi_node2.xml* script. It shows the runtime and energy consumption achieved by different numbers of processes and threads used. The size of the input deck was halved in each dimension to fit in one node. In this case, two nodes were used.
vlasiator_single_node_comp: Results of the *vlasiator_single_node_comp.xml* script. It compares the runtime and energy consumption of different numbers of processes and threads in two versions of the tool. The size of the input deck was halved in each dimension to fit in one node. Two versions without load balancing were used in this run to measure the measurement overhead. The other tool version is: 7d8b4d9d96ea4304e1021d45b3574da072e5b353