module EmgTest {

  enum Ports_RateGroups {
    rateGroup1
    rateGroup2
  }

  # Index of the command source EMG uses on the command dispatcher. The ComCcsds stack uses index 0.
  constant EMG_CMD_SOURCE = 1

  deployment topology EmgTest {
    instance CdhCore.Subtopology
    instance ComCcsds.Subtopology
    instance DataProducts.Subtopology

    instance posixTime
    instance rateGroup1Comp
    instance rateGroup2Comp
    instance rateGroupDriverComp
    instance linuxTimer
    instance comDriver
    instance eventSplitter
    instance emg
    instance demo

    command connections instance CdhCore.cmdDisp

    event connections instance CdhCore.events

    telemetry connections instance CdhCore.tlmSend

    text event connections instance CdhCore.textLogger

    health connections instance CdhCore.$health

    time connections instance posixTime

    connections RateGroups {
      linuxTimer.CycleOut -> rateGroupDriverComp.CycleIn

      rateGroupDriverComp.CycleOut[Ports_RateGroups.rateGroup1] -> rateGroup1Comp.CycleIn
      rateGroup1Comp.RateGroupMemberOut[0] -> CdhCore.Subtopology.tlmSendRun
      rateGroup1Comp.RateGroupMemberOut[1] -> ComCcsds.Subtopology.comQueueRun
      rateGroup1Comp.RateGroupMemberOut[2] -> CdhCore.Subtopology.cmdDispRun
      rateGroup1Comp.RateGroupMemberOut[3] -> ComCcsds.Subtopology.aggregatorTimeout
      rateGroup1Comp.RateGroupMemberOut[4] -> CdhCore.Subtopology.healthRun
      rateGroup1Comp.RateGroupMemberOut[5] -> ComCcsds.Subtopology.bufferManagerSchedIn
      rateGroup1Comp.RateGroupMemberOut[6] -> CdhCore.Subtopology.eventsRun
      rateGroup1Comp.RateGroupMemberOut[7] -> emg.schedIn
      rateGroup1Comp.RateGroupMemberOut[8] -> demo.schedIn

      # The data product components are on their own rate group, so a test waiting in EMG's tick does not hold them
      rateGroupDriverComp.CycleOut[Ports_RateGroups.rateGroup2] -> rateGroup2Comp.CycleIn
      rateGroup2Comp.RateGroupMemberOut[0] -> DataProducts.Subtopology.dpBufferManagerSchedIn
      rateGroup2Comp.RateGroupMemberOut[1] -> DataProducts.Subtopology.dpWriterSchedIn
      rateGroup2Comp.RateGroupMemberOut[2] -> DataProducts.Subtopology.dpMgrSchedIn
    }

    # The demo component makes data products, which the DataProducts subtopology writes under DpCat/ for EMG to check.
    # Without these EMG still runs, and only the data product tests fail.
    connections DataProducts_Demo {
      demo.productGetOut -> DataProducts.Subtopology.productGetIn
      demo.productSendOut -> DataProducts.Subtopology.productSendIn
    }

    connections Communications {
      comDriver.allocate   -> ComCcsds.Subtopology.commsBufferGetCallee
      comDriver.deallocate -> ComCcsds.Subtopology.commsBufferSendIn

      comDriver.$recv                          -> ComCcsds.Subtopology.drvReceiveIn
      ComCcsds.Subtopology.drvReceiveReturnOut -> comDriver.recvReturnIn

      ComCcsds.Subtopology.drvSendOut -> comDriver.$send
      comDriver.ready                 -> ComCcsds.Subtopology.drvConnected
    }

    connections ComCcsds_CdhCore {
      CdhCore.Subtopology.tlmSendPktSend -> ComCcsds.Subtopology.comPacketQueueIn[ComCcsds.Ports_ComPacketQueue.TELEMETRY]

      ComCcsds.Subtopology.commandOut  -> CdhCore.Subtopology.seqCmdBuff
      CdhCore.Subtopology.seqCmdStatus -> ComCcsds.Subtopology.cmdResponseIn
    }

    # EMG is added to a deployment by this block, the EMG_CMD_SOURCE command source, its rate group entry and its
    # instance. To take EMG out, connect eventsPktSend straight to the packet queue again, as the
    # ComCcsds_CdhCore block does for telemetry, and remove the rest.
    connections Emg {
      # Events: the packet stream is split, one copy for the ground and one for EMG
      CdhCore.Subtopology.eventsPktSend -> eventSplitter.comIn
      eventSplitter.comOut[0] -> ComCcsds.Subtopology.comPacketQueueIn[ComCcsds.Ports_ComPacketQueue.EVENTS]
      eventSplitter.comOut[1] -> emg.eventPktIn

      # Telemetry: EMG reads the current value of a channel from the channel store
      emg.tlmGet -> CdhCore.tlmSend.TlmGet

      # Commands: EMG sends commands as a sequencer does, and gets the responses back
      emg.cmdOut -> CdhCore.Subtopology.seqCmdBuff[EMG_CMD_SOURCE]
      CdhCore.Subtopology.seqCmdStatus[EMG_CMD_SOURCE] -> emg.cmdResponseIn

      # Reset: the demo ends the process, and the run script starts it again
      emg.resetRequest -> demo.resetIn
    }

  }

}
