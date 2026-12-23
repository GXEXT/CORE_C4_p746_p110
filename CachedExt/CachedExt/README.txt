GXSecurityILCached and the world database
========================================

Set the world database for this CacheD installation in l2cache.ini.

[GXSecurityIL]
WorldDatabase=lin2world

Replace lin2world with the database for this world before starting CacheD.
PacketHandler::Initialize reads this setting once at startup. Database names
can contain up to 128 ASCII letters, digits and underscores.

The setting selects the database that owns dbo.lin_GXSecurityIL_ApplyBan
and dbo.lin_GXSecurityIL_LoadBans. A missing or invalid name prevents both
calls to avoid writing to a different world. Check the CacheD log and
restart CacheD after correcting the configuration.
