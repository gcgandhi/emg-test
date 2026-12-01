module EmgTest {

    @ A small component for Svc::Emg to test. It keeps a counter, which commands set and bump, and reports every
    @ change as an event and as telemetry, so a suite can check all three paths: command, event, and channel.
    passive component EmgDemo {

        @ Rate group tick; counts ticks
        sync input port schedIn: Svc.Sched

        import Fw.Command

        import Fw.Event

        import Fw.Channel

        time get port timeCaller

        @ Set the counter to a value
        sync command SET_COUNTER(
            value: U32  @< new counter value
        ) opcode 0x00

        @ Add to the counter; refuses a total above the limit
        sync command ADD_TO_COUNTER(
            amount: U32  @< amount to add
        ) opcode 0x01

        @ A command that always fails, to check that a refusal is seen
        sync command ALWAYS_FAILS opcode 0x02

        @ The counter changed
        event CounterChanged(
            value: U32  @< the new value
        ) severity activity high id 0x00 format "Counter is now {}"

        @ An addition was refused
        event AddRefused(
            amount: U32  @< amount that was refused
            limit: U32   @< largest total allowed
        ) severity warning low id 0x01 format "Adding {} would pass the limit {}"

        @ The counter
        telemetry Counter: U32 id 0x00

        @ Ticks seen since start
        telemetry Ticks: U32 id 0x01

        @ A signed channel, the negative of the counter, to check a different type
        telemetry Negated: I32 id 0x02

    }

}
