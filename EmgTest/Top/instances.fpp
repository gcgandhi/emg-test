module EmgTest {

  module Default {
    constant QUEUE_SIZE = 10
    constant STACK_SIZE = 64 * 1024
  }

  # The demo component's ids start here. The suites add the offsets that EmgDemo publishes to this base.
  module Ids {
    constant DEMO_BASE_ID = 0x10031000
  }

  instance rateGroup1Comp: Svc.ActiveRateGroup base id 0x10001000 \
    queue size Default.QUEUE_SIZE \
    stack size Default.STACK_SIZE \
    priority 43

  instance rateGroup2Comp: Svc.ActiveRateGroup base id 0x10002000 \
    queue size Default.QUEUE_SIZE \
    stack size Default.STACK_SIZE \
    priority 42

  instance posixTime: Svc.PosixTime base id 0x10020000
  instance rateGroupDriverComp: Svc.RateGroupDriver base id 0x10021000
  instance linuxTimer: Svc.LinuxTimer base id 0x10024000
  instance comDriver: Drv.TcpClient base id 0x10025000

  @ Copies the event packet stream: one output continues to the ground, one goes to EMG
  instance eventSplitter: Svc.ComSplitter base id 0x10026000

  instance emg: Svc.Emg base id 0x10030000 \
    queue size Default.QUEUE_SIZE \
    stack size Default.STACK_SIZE \
    priority 40

  instance demo: EmgTest.EmgDemo base id Ids.DEMO_BASE_ID

}
