DefinitionBlock ("", "DSDT", 2, "BUGGIE", "SERENITY", 0x00000001)
{
    Event (EVT0)

    ThermalZone (THM0)
    {
        Event (EVT1)
        Name (VAL0, 0x1234)
    }

    Name (VAL1, 0x5678)
}
