DefinitionBlock ("", "DSDT", 2, "BUGGIE", "SERENITY", 0x00000001)
{
    Scope (\_SB)
    {
        Name (TARG, Zero)
    }

    Method (TEST, 1, NotSerialized)
    {
        Store (Arg0, \_SB.TARG)
        Add (\_SB.TARG, 3, \_SB.TARG)
        Return (\_SB.TARG)
    }
}
