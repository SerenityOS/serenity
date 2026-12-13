DefinitionBlock ("", "DSDT", 2, "BUGGIE", "SERENITY", 0x00000001)
{
    Name (VAL0, 0x42)

    Method (PRES, 0, NotSerialized)
    {
        Return (CondRefOf (VAL0, Local0))
    }

    Method (PREF, 0, NotSerialized)
    {
        CondRefOf (VAL0, Local0)
        Add (Local0, One, Local1)
        Return (Local1)
    }

    Method (MISS, 0, NotSerialized)
    {
        Return (CondRefOf (NONE, Local0))
    }

    Method (MPRV, 0, NotSerialized)
    {
        Store (0x55, Local0)
        CondRefOf (NONE, Local0)
        Return (Local0)
    }
}
