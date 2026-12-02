//===- RMSchedule.td - RM Scheduling -----------------------*- tablegen -*-===//

def RMSchedModel : SchedMachineModel {
  let NoModel = 1;
  let CompleteModel = 0;
}
