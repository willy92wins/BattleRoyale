#ifdef SERVER
class BattleRoyaleState: Timeable
{
    protected ref array<PlayerBase> m_Players;
    protected bool b_IsActive;
    protected bool b_IsPaused;
    protected bool b_IsFrozen;
    protected float f_FrozenAt;
    protected float f_FrozenTotal;
    protected bool b_IsDebug;

	// Track the number of players in the game when the game starts - shared between all states
    static int i_NumStartingPlayers = 0;
    static ref map<string, string> s_MatchPlayerNames;

    // Last SetMatchPhase broadcast (EBRMatchPhase, seconds or -1, mission time in ms), replayed to late connections
    static int s_MatchPhase = 0;
    static int s_MatchPhaseSeconds = -1;
    static int s_MatchPhaseSentAt = 0;
    static bool s_MatchPhaseFrozen = false;

    //static int i_StartingZone = 1; // Default zone is the biggest one

#ifdef Carim
    bool hide_players_endgame = false;
    int m_CachedGroupsCount = -1;
    int m_CachedGroupsPlayers = -1;
    float m_GroupsCountComputedAt = -1000;
#endif

    static ref array<string> s_BadTeleportSurfaces;
    protected ref array<Object> m_TeleportExcluded;
    protected ref array<Object> m_TeleportCollided;

    string GetName()
    {
        return "Unknown State";
    }

    void BattleRoyaleState()
    {
        m_Players = new array<PlayerBase>();

        b_IsActive = false;
        b_IsPaused = false;
        b_IsFrozen = false;
        f_FrozenAt = 0;
        f_FrozenTotal = 0;
        b_IsDebug = false;

        if (!s_BadTeleportSurfaces)
        {
            s_BadTeleportSurfaces = new array<string>();
            s_BadTeleportSurfaces.Insert("nam_seaice");
            s_BadTeleportSurfaces.Insert("nam_lakeice_ext");
        }
        m_TeleportExcluded = new array<Object>();
        m_TeleportCollided = new array<Object>();

#ifdef Carim
        // Group count is sent from OnPlayerCountChanged, not on a timer
        BattleRoyaleGameData m_GameSettings = BattleRoyaleConfig.GetConfig().GetGameData();
        if(m_GameSettings)
        {
            hide_players_endgame = m_GameSettings.hide_players_endgame;
        }
#endif
    }

    void Update(float timeslice)
    {

    }

    //state controls
    void Activate()
    {
    	BattleRoyaleUtils.Debug(string.Format("BattleRoyaleState::Activate: %1", GetName()));
        //Note: this is called AFTER players are added
        b_IsActive = true;
        b_IsPaused = false;
        b_IsFrozen = false;
        f_FrozenAt = 0;
        f_FrozenTotal = 0;
        s_MatchPhaseFrozen = false;

        // Lobby states do not send positions; every match state sends them once, with the players it received
        if (!b_IsDebug)
            OnPlayerCountChanged();
    }

    //! Serial matches: the next match starts without the names and phase of the finished one
    static void ResetMatchStatics()
    {
        i_NumStartingPlayers = 0;
        if (s_MatchPlayerNames)
            s_MatchPlayerNames.Clear();
        s_MatchPhase = 0;
        s_MatchPhaseSeconds = -1;
        s_MatchPhaseSentAt = 0;
        s_MatchPhaseFrozen = false;
    }

    //! Serial matches: removes the delayed calls this state queued, before a new match replaces it
    void CancelPendingWork()
    {
    }

    protected void RememberMatchPlayers()
    {
        if (!s_MatchPlayerNames)
            s_MatchPlayerNames = new map<string, string>();

        for (int i = 0; i < m_Players.Count(); i++)
        {
            PlayerBase player = m_Players[i];
            if (!player || !player.GetIdentity())
                continue;
            s_MatchPlayerNames.Set(player.GetIdentity().GetPlainId(), player.GetIdentity().GetName());
        }
    }

    protected void BroadcastMatchPhase(int phase, int seconds)
    {
        s_MatchPhase = phase;
        s_MatchPhaseSeconds = seconds;
        s_MatchPhaseSentAt = GetGame().GetTime();
        s_MatchPhaseFrozen = b_IsFrozen;
        GetRPCManager().SendRPC(RPC_DAYZBR_NAMESPACE, "SetMatchPhase", new Param2<int, int>(phase, seconds), true);
    }

    //! Seconds left on the timer of the last broadcast phase, -1 when that phase has no timer
    static int GetMatchPhaseSecondsLeft()
    {
        int seconds = s_MatchPhaseSeconds;
        if (s_MatchPhaseFrozen)
            return seconds;

        if (seconds > 0)
        {
            seconds -= (GetGame().GetTime() - s_MatchPhaseSentAt) / 1000;
            if (seconds < 0)
                seconds = 0;
        }
        return seconds;
    }

    //! Sends the last broadcast phase to a client that connects after it, with the seconds left on its timer
    static void SendMatchPhaseTo(PlayerIdentity identity)
    {
        if (!identity)
            return;

        int seconds = GetMatchPhaseSecondsLeft();

        GetRPCManager().SendRPC(RPC_DAYZBR_NAMESPACE, "SetMatchPhase", new Param2<int, int>(s_MatchPhase, seconds), true, identity);
    }

    //! Per-state monotonic clock that halts while the state is frozen
    float GetStateClock()
    {
        if (b_IsFrozen)
            return f_FrozenAt - f_FrozenTotal;

        return GetGame().GetTickTime() - f_FrozenTotal;
    }

    //! True while this state keeps the players' controls locked (the start of the match)
    bool IsInputLocked()
    {
        return false;
    }

    bool CanFreeze()
    {
        return false;
    }

    bool CanAdjustTime()
    {
        return false;
    }

    bool IsFrozen()
    {
        return b_IsFrozen;
    }

    //! Evaluated while frozen so a decisive elimination still ends the match
    bool IsMatchDecided()
    {
        return false;
    }

    //! Seconds left on the phase timer, -1 when none
    int GetPhaseSecondsLeft()
    {
        return -1;
    }

    //! Seconds left on the active HUD countdown, -1 when none
    int GetCountdownSecondsLeft()
    {
        return -1;
    }

    //! Seconds left reported to the admin panel, -1 when none
    int GetAdminTimeLeft()
    {
        return GetPhaseSecondsLeft();
    }

    //! Current play circle of this state, false when no zone is in force
    bool GetCurrentCircle(out vector center, out float radius)
    {
        center = "0 0 0";
        radius = 0.0;
        return false;
    }

    int GetAdminZoneNumber()
    {
        return 0;
    }

    float GetAdminZoneRadius()
    {
        return 0.0;
    }

    int GetAdminPhaseEnum()
    {
        return s_MatchPhase;
    }

    bool AdjustTime(int deltaSeconds, out int appliedDelta, out string reasonKey)
    {
        appliedDelta = 0;
        reasonKey = "STR_BR_PANEL_ERR_WRONG_PHASE";
        return false;
    }

    //! Override for states with an internal sub-phase that admin Next advances before leaving the state.
    //! Return true when Next was handled internally without deactivating the state.
    bool HandleAdminNext()
    {
        return false;
    }

    protected void OnFreeze()
    {
    }

    protected void OnUnfreeze(float frozenSeconds)
    {
    }

    protected void SendResumeSync()
    {
    }

    protected void LogPanelCallback(string callbackName)
    {
#ifdef DIAG_DEVELOPER
        Print("[BRPanel] Callback state=" + GetName() + " fn=" + callbackName + " tick=" + GetGame().GetTickTime().ToString() + " clock=" + GetStateClock().ToString() + " active=" + IsActive().ToString());
#endif
    }

    //! Sends the frozen state snapshot to one client, or to every client when identity is null
    void SendFrozenSnapshotTo(PlayerIdentity identity)
    {
        int phaseSec = GetPhaseSecondsLeft();
        int cdSec = GetCountdownSecondsLeft();
        vector center = "0 0 0";
        float radius = 0.0;
        bool hasCircle = GetCurrentCircle(center, radius);
        if (hasCircle && radius > 0.0)
            GetRPCManager().SendRPC(RPC_DAYZBR_NAMESPACE, "UpdateCurrentPlayArea", new Param2<vector, float>(center, radius), true, identity);

        GetRPCManager().SendRPC(RPC_DAYZBR_NAMESPACE, "SetMatchFrozen", new Param5<bool, int, int, vector, float>(true, phaseSec, cdSec, center, radius), true, identity);
    }

    bool Freeze()
    {
        if (!IsActive() || !CanFreeze() || b_IsFrozen)
            return false;

        b_IsFrozen = true;
        b_IsPaused = true;
        f_FrozenAt = GetGame().GetTickTime();
        PauseTimers();
        OnFreeze();

        s_MatchPhaseSeconds = GetPhaseSecondsLeft();
        s_MatchPhaseSentAt = GetGame().GetTime();
        s_MatchPhaseFrozen = true;

        SendFrozenSnapshotTo(null);
        MessagePlayersUntranslated("STR_BR_MATCH_FROZEN");

#ifdef DIAG_DEVELOPER
        Print("[BRPanel] Freeze state=" + GetName() + " tick=" + f_FrozenAt.ToString() + " clock=" + GetStateClock().ToString() + " phaseLeft=" + s_MatchPhaseSeconds.ToString());
#endif
        return true;
    }

    bool Unfreeze(bool silent = false, bool notifyOnSilent = false)
    {
        if (!b_IsFrozen)
            return false;

        float now = GetGame().GetTickTime();
        float dt = now - f_FrozenAt;
        if (dt < 0)
            dt = 0;

        f_FrozenTotal = f_FrozenTotal + dt;
        b_IsFrozen = false;
        b_IsPaused = false;
        s_MatchPhaseFrozen = false;

        ContinueTimers();
        OnUnfreeze(dt);

        GetRPCManager().SendRPC(RPC_DAYZBR_NAMESPACE, "SetMatchFrozen", new Param5<bool, int, int, vector, float>(false, -1, -1, "0 0 0", 0.0), true);

        if (!silent)
        {
            s_MatchPhaseSeconds = GetPhaseSecondsLeft();
            s_MatchPhaseSentAt = GetGame().GetTime();
            SendResumeSync();
            MessagePlayersUntranslated("STR_BR_MATCH_RESUMED");
        }
        else if (notifyOnSilent)
        {
            MessagePlayersUntranslated("STR_BR_MATCH_RESUMED");
        }

#ifdef DIAG_DEVELOPER
        Print("[BRPanel] Unfreeze state=" + GetName() + " silent=" + silent.ToString() + " dt=" + dt.ToString() + " clock=" + GetStateClock().ToString());
#endif
        return true;
    }

    void Deactivate()
    {
    	BattleRoyaleUtils.Debug(string.Format("BattleRoyaleState::Deactivate: %1", GetName()));
        //Note: this is called BEFORE players are removed
        if (b_IsFrozen)
            Unfreeze(true, false);

        //--- stop all timers unconditionally
        StopTimers();

        b_IsActive = false;
    }

    bool IsActive()
    {
        return b_IsActive;
    }

    bool IsPaused()
    {
        return b_IsFrozen;
    }

    void Pause()
    {
        Freeze();
    }

    void Resume()
    {
        Unfreeze(false, false);
    }

    bool IsComplete()
    {
        //state cannot complete if frozen
        if (b_IsFrozen)
            return false;

        return !IsActive();
    }

    bool SkipState(BattleRoyaleState _previousState)  //if true, we will skip activating/deactivating this state entirely
    {
        return false;
    }

    ref array<PlayerBase> GetPlayers()
    {
        return m_Players;
    }

    void AddPlayer(PlayerBase player)
    {
    	if (BattleRoyaleUtils.CheckLogLevel(BattleRoyaleUtils.INFO)) BattleRoyaleUtils.Info(string.Format("BattleRoyaleState::AddPlayer: %1", player.BR_GetPlayerName()));
        m_Players.Insert( player );
        player.br_in_current_state = true;
        OnPlayerCountChanged();
    }

    void RemovePlayer(PlayerBase player)
    {
        if (b_IsDebug && player)
        {
            player.SetAllowDamage(true);
            if (VitalsNeedHeal(player))
                player.Heal();
        }

        // A killed or disconnected player is removed by the state, then again by BattleRoyaleServer:
        // only the first removal changes the count and resends it to every client
        if (!ContainsPlayer(player))
            return;

    	if (BattleRoyaleUtils.CheckLogLevel(BattleRoyaleUtils.INFO)) BattleRoyaleUtils.Info(string.Format("BattleRoyaleState::RemovePlayer: %1", player.BR_GetPlayerName()));
        m_Players.RemoveItem(player);
        player.br_in_current_state = false;
        OnPlayerCountChanged();
    }

    ref array<PlayerBase> RemoveAllPlayers()
    {
    	if (BattleRoyaleUtils.CheckLogLevel(BattleRoyaleUtils.DEBUG)) BattleRoyaleUtils.Debug(string.Format("BattleRoyaleState::RemoveAllPlayers: removed %1 players", m_Players.Count()));
        ref array<PlayerBase> result_array = new array<PlayerBase>();
        result_array.InsertAll(m_Players);
        if (b_IsDebug)
        {
            foreach (PlayerBase leaving: result_array)
            {
                if (!leaving)
                    continue;
                leaving.SetAllowDamage(true);
                if (VitalsNeedHeal(leaving))
                    leaving.Heal();
            }
        }
        foreach (PlayerBase removed_player: result_array)
        {
            if (removed_player)
                removed_player.br_in_current_state = false;
        }
        m_Players.Clear();
        OnPlayerCountChanged();
        return result_array;
    }

    static bool VitalsNeedHeal(PlayerBase player)
    {
        if (!player)
            return false;
        if (player.GetHealth("", "Health") < player.GetMaxHealth("", "Health"))
            return true;
        if (player.GetHealth("", "Blood") < player.GetMaxHealth("", "Blood"))
            return true;
        if (player.GetHealth("", "Shock") < player.GetMaxHealth("", "Shock"))
            return true;
        return false;
    }

    bool ContainsPlayer(PlayerBase player)
    {
        return (m_Players.Find(player) >= 0);
    }

	void OnPlayerTick(PlayerBase player, float timeslice)
	{
	}

	//player count changed event handler
	protected void OnPlayerCountChanged()
	{
		//BattleRoyaleUtils.Trace("OnPlayerCountChanged()");
		if(IsActive())
		{
			int nb_players, nb_groups;

			nb_players = GetPlayers().Count();
#ifdef Carim
			int groups_count = GetGroupsCount();

			if(nb_players < 10 && hide_players_endgame && !b_IsDebug)
				nb_groups = -1;
			else
				nb_groups = groups_count;
			if (!b_IsDebug)
				UpdateTopPosition( groups_count );
#else
			nb_groups = -2;
			if (!b_IsDebug)
				UpdateTopPosition( nb_players );
#endif

			//BattleRoyaleUtils.Trace(string.Format("OnPlayerCountChanged: %1 %2", nb_players, nb_groups));
			// Serial turnover: the count broadcast is held while players return (asked each time, so an
			// aborted turnover releases it on its own) and sent once per batch by BroadcastPlayerCount
			BattleRoyaleServer server = BattleRoyaleServer.GetInstance();
			if (server && server.IsReturningPlayers())
				return;

			GetRPCManager().SendRPC( RPC_DAYZBR_NAMESPACE, "SetPlayerCount", new Param2<int, int>( nb_players, nb_groups ), true);
		}
	}

	//! The current player count to every client, once per return batch while OnPlayerCountChanged is held
	void BroadcastPlayerCount()
	{
		if (!IsActive())
			return;

		int nb_players = GetPlayers().Count();
		int nb_groups = -2;
#ifdef Carim
		nb_groups = GetGroupsCount();
		if (nb_players < 10 && hide_players_endgame && !b_IsDebug)
			nb_groups = -1;
#endif
		GetRPCManager().SendRPC( RPC_DAYZBR_NAMESPACE, "SetPlayerCount", new Param2<int, int>( nb_players, nb_groups ), true);
	}

	//! The counts of the last OnPlayerCountChanged, to one client whose HUD was reset after it (waiting room)
	void SendPlayerCountTo(PlayerIdentity identity)
	{
		if (!identity || !IsActive())
			return;

		int nb_players = GetPlayers().Count();
		int nb_groups = -2;
#ifdef Carim
		nb_groups = GetGroupsCount();
		if (nb_players < 10 && hide_players_endgame && !b_IsDebug)
			nb_groups = -1;
#endif
		GetRPCManager().SendRPC( RPC_DAYZBR_NAMESPACE, "SetPlayerCount", new Param2<int, int>( nb_players, nb_groups ), true, identity );
	}

    void UpdateTopPosition( int position )
    {
		for(int i = 0; i < GetPlayers().Count(); i++)
		{
			PlayerBase player = GetPlayers()[i];
			player.SetBRPosition( position );
			GetRPCManager().SendRPC( RPC_DAYZBR_NAMESPACE, "SetTopPosition", new Param1<int>( position ), true, player.GetIdentity() );
		}
    }

    void MessagePlayer(PlayerBase player, string message, float time = DAYZBR_MSG_TIME, string param1 = "", string param2 = "", string param3 = "", string param4 = "", string param5 = "")
    {
        if(player)
        {
            PlayerIdentity identity = player.GetIdentity();
            if(identity)
            {
            	BattleRoyaleUtils.Info(string.Format("MessagePlayer: %1 %2", identity.GetName(), message));
                StringLocaliser title = new StringLocaliser( "" );
                title.Set( -1, DAYZBR_MSG_TITLE, false );
                StringLocaliser text = new StringLocaliser( message, param1, param2, param3, param4, param5 );
                NotificationSystem.Create( title, text, DAYZBR_MSG_IMAGE, COLOR_BR_INFO, time, identity );
            }
        }
    }

	/*
	 * Send a message to all players, with standard message duration
	 * @param message The message to send
	 */
    void MessagePlayersUntranslated(string message, string param1 = "", string param2 = "", string param3 = "", string param4 = "", string param5 = "")
	{
		MessagePlayersUntranslatedTimed(message, DAYZBR_MSG_TIME, param1, param2, param3, param4, param5);
	}

	/*
	 * Send a message to all players, with custom message duration
	 * @param message The message to send
	 * @param time The time to display the message for
	 */
	void MessagePlayersUntranslatedTimed(string message, float time = DAYZBR_MSG_TIME, string param1 = "", string param2 = "", string param3 = "", string param4 = "", string param5 = "")
	{
		BattleRoyaleUtils.Info(string.Format("MessagePlayersUntranslated: %1", message));
		GetRPCManager().SendRPC( RPC_DAYZBR_NAMESPACE, "NotificationMessage", new Param7<string, float, string, string, string, string, string>( message, time, param1, param2, param3, param4, param5 ), true);
	}

    /*
	 * Send a message to a specific player, with standard message duration
	 * @param player The player to send the message to
	 * @param message The message to send
	 */
	void MessagePlayerUntranslated(PlayerBase player, string message, string param1 = "", string param2 = "", string param3 = "", string param4 = "", string param5 = "")
	{
		MessagePlayerUntranslatedTimed(player, message, DAYZBR_MSG_TIME, param1, param2, param3, param4, param5);
	}

	/*
	 * Send a message to a specific player, with custom message duration
	 * @param player The player to send the message to
	 * @param message The message to send
	 * @param time The time to display the message for
	 */
	void MessagePlayerUntranslatedTimed(PlayerBase player, string message, float time = DAYZBR_MSG_TIME, string param1 = "", string param2 = "", string param3 = "", string param4 = "", string param5 = "")
	{
	    if(player)
	    {
	    	if(player.GetIdentity())
	    	{
	    		BattleRoyaleUtils.Info(string.Format("MessagePlayerUntranslated: %1 %2", player.BR_GetPlayerName(), message));
	    		GetRPCManager().SendRPC( RPC_DAYZBR_NAMESPACE, "NotificationMessage", new Param7<string, float, string, string, string, string, string>( message, time, param1, param2, param3, param4, param5 ), true, player.GetIdentity());
	    	}
	    }
	}

    protected bool IsSafeForTeleport(float x, float y, float z, bool check_zone = true)
    {
        BattleRoyaleSpawnsData m_SpawnsSettings = BattleRoyaleConfig.GetConfig().GetSpawnsData();

    	// Check if in zone (if needed)
        if(check_zone)
        {
            if(!BattleRoyaleZone.GetZone(GetDynamicStartingZone(i_NumStartingPlayers)).IsInZone(x, z))
                return false;
        }

        // Avoid the sea
        if(GetGame().SurfaceIsSea(x, z))
            return false;

		// Avoid the ponds
        if(GetGame().SurfaceIsPond(x, z))
            return false;

		// Avoid the roads
//        if(GetGame().SurfaceRoadY(x, z) != y)
//            return false;

		// Avoid namalsk ice (and others)
        string surface_type;
        GetGame().SurfaceGetType(x, z, surface_type);
        if(s_BadTeleportSurfaces && s_BadTeleportSurfaces.Find(surface_type) != -1)
            return false;

		// Avoid objects
        vector position;
        position[0] = x;
        position[1] = y;
        position[2] = z;

        vector start = position + Vector( 0, 10, 0 );
        vector end = position;
        float radius = 2.5;

        PhxInteractionLayers collisionLayerMask = PhxInteractionLayers.VEHICLE|PhxInteractionLayers.BUILDING|PhxInteractionLayers.DOOR|PhxInteractionLayers.ITEM_LARGE|PhxInteractionLayers.FENCE;
        Object m_HitObject;
        vector m_HitPosition;
        vector m_HitNormal;
        float m_HitFraction;
        bool m_Hit = DayZPhysics.SphereCastBullet( start, end, radius, collisionLayerMask, NULL, m_HitObject, m_HitPosition, m_HitNormal, m_HitFraction );

        if(m_Hit)
            return false;

        // New Geometry check
        if (!m_TeleportExcluded)
            m_TeleportExcluded = new array<Object>();
        if (!m_TeleportCollided)
            m_TeleportCollided = new array<Object>();
        m_TeleportExcluded.Clear();
        m_TeleportCollided.Clear();
        vector box_position;
        box_position[0] = position[0];
        box_position[1] = position[1];
        box_position[2] = position[2];
        if( GetGame().IsBoxCollidingGeometry(box_position, "0 0 0", "2 10 2", ObjIntersectFire, ObjIntersectGeom, m_TeleportExcluded, m_TeleportCollided) )
        {
            if( m_TeleportCollided.Count() > 0)
            {
                BattleRoyaleUtils.Trace("New IsSafeForTeleport Geometry check is true !");
#ifdef BR_TRACE_ENABLED
                Print( m_TeleportCollided );
                for (int i = 0; i < m_TeleportCollided.Count(); ++i)
                {
                    string objectClass = m_TeleportCollided.Get(i).GetType();
                    BattleRoyaleUtils.Trace( "objectClass: " + objectClass );
                }

                string text = "";
                foreach (Object object: m_TeleportCollided)
                    text += " | " + Object.GetDebugName(object);
                if (text != "")
                    BattleRoyaleUtils.Trace(text);
#endif
            }

			return false;
        }

        return true;
    }

#ifdef Carim
	/*
	 * Get the number of groups in the game
	 * Quickly iterate over the parties and count the number of groups
	 * @return The number of groups
	 */
	int GetGroupsCount()
	{
		// Early return if no players
		if (m_Players.Count() == 0)
			return 0;

		// No cheap Carim membership event was found. While the state is active the
		// count is recomputed at most once every 5 seconds. IsComplete polls this every 0.1s.
		bool same_players = m_CachedGroupsPlayers == m_Players.Count() && m_CachedGroupsCount >= 0;
		if (same_players && IsActive() && (GetGame().GetTickTime() - m_GroupsCountComputedAt) < 5.0)
			return m_CachedGroupsCount;
		if (same_players && !IsActive())
			return m_CachedGroupsCount;

		ref map<string, ref CarimSet> parties = MissionServer.Cast(GetGame().GetMission()).carimModelPartyParties.mutuals;

		// If no parties exist, each player is a solo group
		if (!parties || parties.Count() == 0)
		{
			m_CachedGroupsPlayers = m_Players.Count();
			m_CachedGroupsCount = m_Players.Count();
			m_GroupsCountComputedAt = GetGame().GetTickTime();
			return m_CachedGroupsCount;
		}

		// Create player ID mapping and track processed players
		ref set<PlayerBase> processed_players = new set<PlayerBase>();
		ref map<string, PlayerBase> id_map = new map<string, PlayerBase>();

		// Only create ID map entries for players that are in this state
		foreach (PlayerBase player : m_Players)
		{
			if (player && player.GetIdentity())
				id_map.Insert(player.GetIdentity().GetId(), player);
		}

		int group_count = 0;

		// Process parties more efficiently
		foreach (string leader_id, ref CarimSet party_members : parties)
		{
			// Skip if party has no members or leader isn't in our ID map
			PlayerBase leader = id_map.Get(leader_id);
			// Check if the leader is valid
			if (!leader)
				continue;
			// Check if the leader has already been processed
			if (processed_players.Find(leader) != -1)
				continue;
			// Check if the party has no members
			if (party_members.Count() == 0)
				continue;

			group_count++;
			processed_players.Insert(leader);

			// Process party members in one pass
			array<string> party_members_arr = party_members.ToArray();
			foreach (string member_id : party_members_arr)
			{
				PlayerBase member = id_map.Get(member_id);
				if (member && m_Players.Find(member) != -1)
					processed_players.Insert(member);
			}
		}

		// Add solo players (not in any group)
		int remaining_players = m_Players.Count() - processed_players.Count();
		group_count += remaining_players;

		m_CachedGroupsPlayers = m_Players.Count();
		m_CachedGroupsCount = group_count;
		m_GroupsCountComputedAt = GetGame().GetTickTime();
		return m_CachedGroupsCount;
	}

    ref array<ref set<PlayerBase>> GetGroups()
    {
        int i;
        ref array<ref set<PlayerBase>> groups = new array<ref set<PlayerBase>>;
        ref array<PlayerBase> m_PlayerWaitList = new array<PlayerBase>;
        m_PlayerWaitList.Copy( m_Players );
        // Create teleport groups

        // Recuperation des parties
        // Recuperation de la partie du joueur
        // Ajout des membres de la partie dans un groupe
        // Suppression de chaque membre de la liste m_PlayerWaitList

		CarimModelPartyParties parties = MissionServer.Cast(GetGame().GetMission()).carimModelPartyParties;
		if (parties)
		{
			BattleRoyaleUtils.Trace("GetGroups: Parties OK");
			if (BattleRoyaleUtils.CheckLogLevel(BattleRoyaleUtils.TRACE)) BattleRoyaleUtils.Trace("Current parties: " + parties.Repr());

			// Create map player id <-> player object
			auto id_map = new map<string, PlayerBase>();
			array<Man> players = new array<Man>;
			GetGame().GetPlayers(players);
			for (i = 0; i < players.Count(); ++i)
			{
				PlayerBase player = PlayerBase.Cast(players.Get(i));
				if (player && player.GetIdentity() && player.IsAlive())
				{
					//BattleRoyaleUtils.Trace("Player: " + player.GetIdentity().GetName());
					id_map.Insert(player.GetIdentity().GetId(), player);
				}
			}

			// Iterate over parties
			ref set<PlayerBase> group;
			// Using parties.mutuals here instead of parties.registered because mutuals represents
			// the set of parties with confirmed mutual agreements, which is required for this logic.
			ref map<string, ref CarimSet> registered_parties = parties.mutuals;
			int partyCount = registered_parties.Count();
			BattleRoyaleUtils.Trace("There is " + partyCount + " parties");
			for (i = 0; i < partyCount; ++i)
			{
				group = new set<PlayerBase>;
				PlayerBase plr = PlayerBase.Cast(id_map.Get(registered_parties.GetKey(i)));  // Get party leader
				if(plr && plr.GetIdentity())
				{
					BattleRoyaleUtils.Trace("Party leader is " + plr.BR_GetPlayerName());
					if(m_PlayerWaitList.Find(plr) != -1)// Test if party leader is still in waiting list
					{
						BattleRoyaleUtils.Trace(plr.BR_GetPlayerName() + " is in the wait list");
						m_PlayerWaitList.Remove(m_PlayerWaitList.Find(plr));
						if (plr && plr.GetIdentity() && plr.IsAlive())
						{
							BattleRoyaleUtils.Trace("Add leader " + plr.BR_GetPlayerName() + " to the group");
							group.Insert(plr);  // Insert guild leader into group
							if (registered_parties.GetElement(i))
							{
								array<string> tmpPlayPart = registered_parties.GetElement(i).ToArray();  // Get party members
								int tmpPlayPartCount = tmpPlayPart.Count();
								BattleRoyaleUtils.Trace("Party have " + tmpPlayPartCount + " more members");
								for(int j = 0; j < tmpPlayPartCount; j++)  // Iterate over party members
								{
									PlayerBase plrpart = id_map.Get(tmpPlayPart.Get(j));
									if ( plrpart )
									{
										BattleRoyaleUtils.Trace("Try to add player " + plrpart.BR_GetPlayerName() + " to teleport group");
										if(m_PlayerWaitList.Find(plrpart) != -1)
										{
											BattleRoyaleUtils.Trace("Added player " + plrpart.BR_GetPlayerName() + " to teleport group");
											m_PlayerWaitList.Remove(m_PlayerWaitList.Find(plrpart));
											group.Insert(plrpart);  // Insert party member into group
										}
									}
								}
							}
							groups.Insert(group);  // Insert group into list of groups
						}
					} else {
						BattleRoyaleUtils.Trace("Party leader is not in waiting list, do nothing");
					}

					if(m_PlayerWaitList.Count() <= 0)
					{
						BattleRoyaleUtils.Trace("No more players in waiting list, skip the remaining players");
						break;
					}
				}
			}
		}

        // Add remaining players
        ref set<PlayerBase> solo_group;
        int pRemCount = m_PlayerWaitList.Count();
        //BattleRoyaleUtils.Trace("Remaining players: " + pRemCount);
        for (i = 0; i < pRemCount; i++)
        {
            //BattleRoyaleUtils.Trace("Remaining player: " + m_PlayerWaitList.Get(i).GetName());
            solo_group = new set<PlayerBase>;
            solo_group.Insert(m_PlayerWaitList.Get(i));
            groups.Insert(solo_group);
        }

        return groups;
    }

    set<PlayerBase> GetGroup(PlayerBase player)
	{
		BattleRoyaleUtils.Trace("GetGroup for player " + player.BR_GetPlayerName());
		ref array<ref set<PlayerBase>> groups = GetGroups();
		for (int i = 0; i < groups.Count(); i++)
		{
			if (BattleRoyaleUtils.CheckLogLevel(BattleRoyaleUtils.TRACE)) BattleRoyaleUtils.Trace("Group " + i + " has " + groups.Get(i).Count() + " players");
			if (groups.Get(i).Find(player) != -1)
			{
				BattleRoyaleUtils.Trace("Found group for player " + player.BR_GetPlayerName());
				return groups.Get(i);
			}
		}

		return null;
	}
#endif

	// Maybe this should be moved to another class, maybe not
    int GetDynamicStartingZone(int num_players)
    {
    	BattleRoyaleZoneData m_ZoneSettings = BattleRoyaleConfig.GetConfig().GetZoneData();
		BattleRoyaleGameData m_GameSettings = BattleRoyaleConfig.GetConfig().GetGameData();
		if ( m_ZoneSettings.use_dynamic_zones )
		{
			// Return the first zone based on number of registered players
			int last_try_zone = 1;
			if (BattleRoyaleUtils.CheckLogLevel(BattleRoyaleUtils.TRACE)) BattleRoyaleUtils.Trace("Number of players registered: " + num_players);
			for(int i_zone = 1; i_zone < m_GameSettings.num_zones; i_zone++)
			{
				if (BattleRoyaleUtils.CheckLogLevel(BattleRoyaleUtils.TRACE)) BattleRoyaleUtils.Trace("Try zone: " + i_zone);
				last_try_zone = i_zone;
				if (BattleRoyaleUtils.CheckLogLevel(BattleRoyaleUtils.TRACE)) BattleRoyaleUtils.Trace("Min player for zone: " + BattleRoyaleZone.GetZone(i_zone).GetZoneMinPlayers());
				if(BattleRoyaleZone.GetZone(i_zone).GetZoneMinPlayers() < num_players)
				{
					if (BattleRoyaleUtils.CheckLogLevel(BattleRoyaleUtils.TRACE)) BattleRoyaleUtils.Trace("It's a match! " + i_zone);
					break;
				}
				if(i_zone == m_GameSettings.num_zones - m_ZoneSettings.min_zone_num)
				{
					if (BattleRoyaleUtils.CheckLogLevel(BattleRoyaleUtils.TRACE)) BattleRoyaleUtils.Trace("Reach the minimum! " + i_zone);
					break;
				}
				if (BattleRoyaleUtils.CheckLogLevel(BattleRoyaleUtils.TRACE)) BattleRoyaleUtils.Trace("No chance we continue...");
			}

			return last_try_zone;
		}

		return 1;  // Default to 1 if dynamic zones are not enabled
	}

	//! first_zone_extra_seconds scaled to the zone the match starts in (its radius / the radius of zone 1): a match of few
	//! players starts in a smaller zone and needs less time before its first closing. Zone 1 keeps the full value
	static int GetFirstZoneExtraSeconds(int starting_zone)
	{
		BattleRoyaleConfig config = BattleRoyaleConfig.GetConfig();
		BattleRoyaleGameData game_settings = config.GetGameData();
		BattleRoyaleZoneData zone_settings = config.GetZoneData();
		int extra = game_settings.first_zone_extra_seconds;
		if (starting_zone <= 1 || !zone_settings.static_sizes)
			return extra;

		int first_index = game_settings.num_zones - 1;
		int start_index = game_settings.num_zones - starting_zone;
		if (start_index < 0 || first_index >= zone_settings.static_sizes.Count() || zone_settings.static_sizes[first_index] <= 0)
			return extra;

		float scaled = extra * zone_settings.static_sizes[start_index] / zone_settings.static_sizes[first_index];
		return Math.Round(scaled);
	}

	void OnPlayerDisconnected(PlayerBase player)
	{
		if(ContainsPlayer( player ))
		{
			RemovePlayer( player );
		}
		else
		{
			Error("Unknown player disconnected! Not in current state?");
		}

		BattleRoyaleServerData m_ServerData = BattleRoyaleConfig.GetConfig().GetServerData();

		if ( m_ServerData.enable_vigrid_api )
		{
			BattleRoyaleUtils.Trace("ScoreWebhook: Sending player score");
			BattleRoyaleServer br_instance = BattleRoyaleServer.GetInstance();
			ScoreWebhook scoreWebhook = new ScoreWebhook( m_ServerData.webhook_jwt_token );
			scoreWebhook.Send( br_instance.match_uuid, player.player_steamid, player.GetBRPosition() );
		}
	}

	void OnPlayerKilled( PlayerBase player, Object source )
	{
		if( ContainsPlayer( player ) )
		{
			RemovePlayer( player );
		}
		else
		{
			Error("Unknown player killed! Not in current state?");
		}

		bool bleed_out = IsBleedOutKill(player, source);
		BroadcastKillFeed(player, source, bleed_out);
		CreditKill(player, source, bleed_out);

		if (!player || !source)
		{
	        BattleRoyaleUtils.Trace("DEBUG: PlayerKilled() player/source does not exist");
	        return;
    	}

		if( player.GetIdentity() )
		{
			BattleRoyaleServerData m_ServerData = BattleRoyaleConfig.GetConfig().GetServerData();
			BattleRoyaleServer br_instance = BattleRoyaleServer.GetInstance();

			if ( m_ServerData.enable_vigrid_api )
			{
				BattleRoyaleUtils.Trace("ScoreWebhook: Sending player score");
				ScoreWebhook scoreWebhook = new ScoreWebhook( m_ServerData.webhook_jwt_token );
				scoreWebhook.Send( br_instance.match_uuid, player.GetIdentity().GetPlainId(), player.GetBRPosition() );

				map<string, string> json_data = new map<string, string>();
				json_data.Insert( "victim", player.GetIdentity().GetPlainId() );
				json_data.Insert( "victim_position", player.GetPosition().ToString() );
				vector killer_position = "0 0 0";

				// Does the source is a carrier and the carrier a Player?
				EntityAI source_ai = EntityAI.Cast( source );
				PlayerBase playerSource;
				if ( source_ai )
					playerSource = PlayerBase.Cast( source_ai.GetHierarchyParent() );
				if (!playerSource)
				{
					// If not, does the source is a Player?
					playerSource = PlayerBase.Cast( source );
				}

				if (player == source)	// deaths not caused by another object (starvation, dehydration, bleeding)
				{
					if (bleed_out && player.br_last_player_hit_by && player.br_last_player_hit_by.GetIdentity())
					{
						json_data.Insert( "killer", player.br_last_player_hit_by.GetIdentity().GetPlainId() );
						json_data.Insert( "cause", "bleeding" );
					}
					else
					{
						// Killed by environmental causes but the the player directly
						json_data.Insert( "killer", "environment" );
					}
				}
				else if ( source.IsInherited(Grenade_Base) || source.IsInherited(LandMineTrap) )
				{
					string killer = "";
					EnScript.GetClassVar(source, "m_ActivatorId", -1, killer);
					json_data.Insert( "killer", killer );
					json_data.Insert( "weapon", source.GetType() );
				}
				else {
					json_data.Insert( "killer_position", source.GetPosition().ToString() );

					// Run over: the player at the wheel, with the vehicle as the weapon
					PlayerBase driver = BattleRoyaleKillFeedClassifier.GetRunOverKiller( player, source );
					if (driver && driver.GetIdentity())
					{
						json_data.Insert( "killer", driver.GetIdentity().GetPlainId() );
						json_data.Insert( "weapon", source.GetType() );
					}
					else if (playerSource && playerSource.GetIdentity())
					{
						json_data.Insert( "killer", playerSource.GetIdentity().GetPlainId() );
						if (source.IsWeapon() || source.IsMeleeWeapon())
						{
							json_data.Insert( "weapon", source.GetType() );
							if ( !source.IsMeleeWeapon() )
							{
								json_data.Insert( "distance", vector.Distance( player.GetPosition(), playerSource.GetPosition() ).ToString() );
							}
						}
						else
						{
							json_data.Insert( "weapon", "fist" );
						}
					}
					else
					{
						//rest, Animals, Zombies
						json_data.Insert( "killer", source.GetType() );
					}
				}

				EventWebhook eventWebhook = new EventWebhook( m_ServerData.webhook_jwt_token );
				eventWebhook.Send( br_instance.match_uuid, "player.kill", JsonFileLoader<map<string, string>>.JsonMakeData( json_data ) );
			}
		}
	}

	//! Seconds after a hit from another player during which a bleed out is still that player's kill
	static const int BLEED_OUT_CREDIT_SECONDS = 300;

	//! True when the victim bled out less than BLEED_OUT_CREDIT_SECONDS after a hit from another player.
	//! A death without a killer names the victim itself (or nothing) as the source; br_bled_out tells blood loss
	//! apart from the other causes, such as thirst or zone damage
	protected bool IsBleedOutKill(PlayerBase victim, Object source)
	{
		if (!victim || (source && source != victim))
			return false;

		if (!victim.br_bled_out || victim.br_last_player_hit_name == "")
			return false;

		// Low on blood, but killed by a zone tick, a fall or another damage that names its cause
		if (BattleRoyaleKillFeedClassifier.HasRecordedCause(victim))
			return false;

		return GetGame().GetTime() - victim.br_last_player_hit_time <= BLEED_OUT_CREDIT_SECONDS * 1000;
	}

	//! Player of this match whose plain id is plain_id, null when gone
	protected PlayerBase FindMatchPlayer(string plain_id)
	{
		if (plain_id == "")
			return null;

		for (int i = 0; i < m_Players.Count(); i++)
		{
			PlayerBase match_player = m_Players[i];
			if (match_player && match_player.GetIdentity() && match_player.GetIdentity().GetPlainId() == plain_id)
				return match_player;
		}

		return null;
	}

	//! Identity of a connected player whose plain id is plain_id, alive or dead; null when not connected
	protected PlayerIdentity FindConnectedIdentity(string plain_id)
	{
		if (plain_id == "")
			return null;

		array<PlayerIdentity> identities = new array<PlayerIdentity>;
		GetGame().GetPlayerIndentities(identities);
		foreach (PlayerIdentity connected : identities)
		{
			if (connected && connected.GetPlainId() == plain_id)
				return connected;
		}

		return null;
	}

	//! Adds one to the HUD kill counter of the player the death is credited to: the one holding the weapon,
	//! the one who set off the grenade or mine, or for a bleed out the last player who hit the victim
	protected void CreditKill(PlayerBase victim, Object source, bool bleed_out)
	{
		PlayerBase killer;
		PlayerIdentity identity;
		if (bleed_out)
		{
			killer = victim.br_last_player_hit_by;
		}
		else if (source)
		{
			EntityAI source_ai = EntityAI.Cast(source);
			if (source_ai)
				killer = PlayerBase.Cast(source_ai.GetHierarchyParent());
			if (!killer)
				killer = PlayerBase.Cast(source);

			// Run over: the player at the wheel
			if (!killer)
				killer = BattleRoyaleKillFeedClassifier.GetRunOverKiller(victim, source);

			// A grenade or mine names who set it off by plain id. That player can be dead by now and still
			// connected, so the identity is looked up among every connected player, not only the living ones
			if (!killer)
			{
				string activator_id = "";
				Grenade_Base grenade = Grenade_Base.Cast(source);
				LandMineTrap mine = LandMineTrap.Cast(source);
				if (grenade)
					activator_id = grenade.GetActivatorId();
				else if (mine)
					activator_id = mine.GetActivatorId();

				identity = FindConnectedIdentity(activator_id);
			}
		}

		if (killer)
		{
			if (killer == victim)
				return;
			identity = killer.GetIdentity();
		}

		if (!identity)
			return;

		// Own grenade or mine
		if (victim && victim.GetIdentity() && victim.GetIdentity().GetPlainId() == identity.GetPlainId())
			return;

		// The same count, kept by the server for the match end webhook
		BattleRoyaleServer br_server = BattleRoyaleServer.GetInstance();
		if (br_server)
			br_server.AddMatchKill(identity.GetPlainId());

		GetRPCManager().SendRPC( RPC_DAYZBR_NAMESPACE, "AddPlayerKill", new Param1<int>(1), true, identity, killer);
	}

	//! Tells every client about the death: cause, names, player ids, weapon and distance (KillFeedEvent, see
	//! BattleRoyale_dev/contracts/rpc-1.0.md). The cause is decided here, clients only draw it
	protected void BroadcastKillFeed(PlayerBase victim, Object source, bool bleed_out)
	{
		string victim_name = "";
		int victim_id = -1;
		if (victim && victim.GetIdentity())
		{
			victim_name = victim.GetIdentity().GetName();
			victim_id = victim.GetIdentity().GetPlayerId();
		}
		else if (victim)
		{
			victim_name = victim.BR_GetPlayerName();
		}

		BattleRoyaleKillFeedEntry entry = new BattleRoyaleKillFeedEntry();
		BattleRoyaleKillFeedClassifier.Classify(victim, source, bleed_out, entry);

		// A grenade or mine names who set it off by plain id. Blowing oneself up names nobody
		if (entry.m_ActivatorId != "" && victim)
		{
			bool own_explosive = false;
			if (victim.GetIdentity())
				own_explosive = victim.GetIdentity().GetPlainId() == entry.m_ActivatorId;

			if (!own_explosive)
			{
				PlayerBase activator = FindMatchPlayer(entry.m_ActivatorId);
				if (activator)
				{
					entry.m_KillerName = activator.GetIdentity().GetName();
					entry.m_KillerId = activator.GetIdentity().GetPlayerId();
					entry.m_Distance = Math.Round(vector.Distance(victim.GetPosition(), activator.GetPosition()));
				}

				// Dead by now: the name it had when the match started, and its id if it is still connected
				if (entry.m_KillerName == "" && s_MatchPlayerNames)
				{
					string stored_name = "";
					if (s_MatchPlayerNames.Find(entry.m_ActivatorId, stored_name))
						entry.m_KillerName = stored_name;

					PlayerIdentity activator_identity = FindConnectedIdentity(entry.m_ActivatorId);
					if (entry.m_KillerName != "" && activator_identity)
						entry.m_KillerId = activator_identity.GetPlayerId();
				}
			}
		}

		int meta = entry.m_Type | (entry.m_Flags << 8);
		GetRPCManager().SendRPC(RPC_DAYZBR_NAMESPACE, "KillFeedEvent", new Param7<int, string, string, string, int, int, int>(meta, entry.m_KillerName, victim_name, entry.m_ItemClass, entry.m_Distance, entry.m_KillerId, victim_id), true);
	}
}

// Base state for the Debug Zone.
// This handles healing / godmode / and teleporting
class BattleRoyaleDebugState: BattleRoyaleState
{
    protected vector v_Center;
    protected float f_Radius;
    protected int i_HealTickTime;
    protected ref array<string> a_AdminsList;

    void BattleRoyaleDebugState()
    {
        b_IsDebug = true;
        BattleRoyaleSpawnsData m_SpawnsSettings = BattleRoyaleConfig.GetConfig().GetSpawnsData();
        BattleRoyaleGameData m_GameSettings = BattleRoyaleConfig.GetConfig().GetGameData();

        if(m_SpawnsSettings && m_GameSettings)
        {
            v_Center = m_SpawnsSettings.spawn_point;
            f_Radius = m_SpawnsSettings.radius;
            a_AdminsList = m_GameSettings.admins_steamid64;
        }
        else
        {
            Error("DEBUG SETTINGS IS NULL!");
            GetGame().RequestExit(0);  // Exit the game
        }

        if(m_GameSettings)
        {
            i_HealTickTime = m_GameSettings.debug_heal_tick_seconds;
        }
        else
        {
            Error("GAME SETTINGS IS NULL");
            i_HealTickTime = DAYZBR_DEBUG_HEAL_TICK;
        }
    }

    override void Activate()
    {
        //Note: this is called AFTER players are added
        b_IsDebug = true;
        super.Activate();
    }

    override string GetName()
    {
        return "Unknown Debug State";
    }

    override void AddPlayer(PlayerBase player)
    {
        if(player)
        {
            player.SetAllowDamage(false); //all players in this state are god mode
            if (VitalsNeedHeal(player))
                player.Heal();
        }

        super.AddPlayer(player);
    }

    //--- debug states must lock players into the debug zone & heal them
    override void OnPlayerTick(PlayerBase player, float timeslice)
    {
        super.OnPlayerTick(player, timeslice);

		// Try to do only a 2D distance between points and not 3D (to avoid the teleport bug on Takistan)
        vector player_position = player.GetPosition();
        float distance = vector.Distance( Vector( player_position[0], 0, player_position[2] ), Vector( v_Center[0], 0, v_Center[2] ) );

        if(distance > f_Radius && !CanGoOutsideLobby(player))
        {
			vector spawn_pos = "0 0 0";
			spawn_pos[0] = Math.RandomFloatInclusive((v_Center[0] - 5), (v_Center[0] + 5));
			spawn_pos[2] = Math.RandomFloatInclusive((v_Center[2] - 5), (v_Center[2] + 5));
			spawn_pos[1] = GetGame().SurfaceY(spawn_pos[0], spawn_pos[2]);

            player.SetPosition(spawn_pos);

			float dir = Math.RandomFloat(0, 360);
			vector playerDir = vector.YawToVector(dir);
			player.SetDirection( Vector(playerDir[0], 0, playerDir[1]) );
        }

        if(player.time_until_heal <= 0)
        {
            player.time_until_heal = i_HealTickTime;
            if (VitalsNeedHeal(player))
                player.Heal();
        }
        player.time_until_heal -= timeslice;
    }

    bool CanGoOutsideLobby(PlayerBase player)
    {
        if(!player)
        {
            Error("Null player in CanGoOutsideLobby");
            return false;
        }
        PlayerIdentity identity = player.GetIdentity();

        if(!identity)
            return false;

        string steamid = identity.GetPlainId();
        if(steamid == "")
        {
            Error("Blank SteamId from identity!");
            return false;
        }

        return (a_AdminsList.Find(steamid) != -1);
    }

    //TODO:
    //DEPRECATED: should pull value from config
    //GOAL: make this protected
    vector GetCenter()
    {
        v_Center[1] = GetGame().SurfaceY(v_Center[0], v_Center[2]);
        return v_Center;
    }

    //! The stored center without resolving its surface height, for 2D checks that do their own SurfaceY on the player
    vector GetCenterXZ()
    {
        return v_Center;
    }

    //DEPRECATED: should pull value from config
    //GOAL: make this protected
    float GetRadius()
    {
        return f_Radius;
    }
}
#endif
