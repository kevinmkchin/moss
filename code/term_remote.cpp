// Claude Code over SSH: a tab whose cmd runs ssh.exe, with claude's title, gets a second ssh of its own to the same
// host (the tab's ssh's options, no prompts: keys or an agent only) running a small sh script there. The script finds
// the claude this ssh session runs (Linux: /proc, its SSH_CLIENT naming this ssh's local port; else the only claude of
// the user's) and streams its transcript, its subagents' and the account's fields back. They're written to a local
// mirror of its config folder, %TEMP%\moss-remote\<host>-<ssh pid>\<folder>, so the tab is a claude tab whose config
// folder is the mirror: the history, the chat view and the account line read it as they read a local claude's.
// Nothing is ever started from the mirror (tabs.txt keeps such a tab as a shell running the same ssh again).

// The script, sent on the ssh's stdin to `sh -s <port>`. Output lines start "@moss ": "claude <cfg>\t<cwd>\t<session>\t
// <file>", "noclaude", "account <email>\t<organization>\t<subscription>\t<environment>", "data <offset> <length> <file>"
// then the bytes, "tick" each round (a closed connection ends it at its next write). Files are relative to the config
// folder. Only the account's email, organization and subscription type leave the host (never a token or key; an
// environment variable holding one is sent as "NAME=set").
static const char g_RemoteScript[] = R"SH(
port="$1"
T=$(mktemp -d 2>/dev/null) || T="/tmp/moss-remote-$$"
mkdir -p "$T" 2>/dev/null
trap 'rm -rf "$T"' EXIT
trap 'exit 0' HUP INT TERM PIPE
TAB=$(printf '\t')
pid=; cfg=; cwd=; envcfg=; said=; acct=; n=0
find_claude() {
    pid=
    if [ -n "$MOSS_FAKE_FIND" ]; then
        IFS='|' read -r pid cfg cwd < "$MOSS_FAKE_FIND" 2>/dev/null || pid=
        envcfg=$cfg
        return
    fi
    one=; count=0
    for d in /proc/[0-9]*; do
        [ -O "$d" ] || continue
        read -r c < "$d/comm" 2>/dev/null || continue
        case "$c" in
            claude) ;;
            *) tr '\0' '\n' < "$d/cmdline" 2>/dev/null | head -n 2 | grep -qE '(^|/)claude$|@anthropic-ai/claude-code' || continue ;;
        esac
        p=${d#/proc/}
        count=$((count + 1))
        [ -n "$one" ] || one=$p
        if [ -n "$port" ] && tr '\0' '\n' < "$d/environ" 2>/dev/null | grep -q "^SSH_CLIENT=[^ ]* $port "; then pid=$p; break; fi
    done
    [ -n "$pid" ] || [ "$count" != 1 ] || pid=$one
    [ -n "$pid" ] || return
    envcfg=$(tr '\0' '\n' < "/proc/$pid/environ" 2>/dev/null | sed -n 's/^CLAUDE_CONFIG_DIR=//p' | head -n 1)
    cfg=${envcfg:-$HOME/.claude}
    cwd=$(readlink "/proc/$pid/cwd")
}
session() {
    s=
    m=$(printf '%s' "$cwd" | sed 's/[^A-Za-z0-9]/-/g')
    if [ -f "$cfg/sessions/$pid.json" ]; then
        s=$(sed -n 's/.*"sessionId" *: *"\([^"]*\)".*/\1/p' "$cfg/sessions/$pid.json" | head -n 1)
    else
        f=$(ls -t "$cfg/projects/$m/"*.jsonl 2>/dev/null | head -n 1)
        [ -z "$f" ] || s=$(basename "$f" .jsonl)
    fi
}
field() {
    grep -o "\"$1\" *: *\"[^\"]*\"" | head -n 1 | sed 's/.*"\([^"]*\)"$/\1/'
}
account() {
    j="$HOME/.claude.json"
    [ -z "$envcfg" ] || j="$cfg/.claude.json"
    o=$(tr -d '\n' < "$j" 2>/dev/null | sed 's/.*"oauthAccount"//')
    email=$(printf '%s' "$o" | field emailAddress)
    org=$(printf '%s' "$o" | field organizationName)
    sub=$(field subscriptionType < "$cfg/.credentials.json" 2>/dev/null)
    env=
    if [ -z "$MOSS_FAKE_FIND" ]; then
        env=$(tr '\0' '\n' < "/proc/$pid/environ" 2>/dev/null | sed -n -e 's/^\(CLAUDE_CODE_USE_[A-Z]*=.*\)$/\1/p' \
              -e 's/^\(ANTHROPIC_MODEL=.*\)$/\1/p' -e 's/^\(ANTHROPIC_API_KEY\)=.*/\1=set/p' \
              -e 's/^\(ANTHROPIC_AUTH_TOKEN\)=.*/\1=set/p' -e 's/^\(CLAUDE_CODE_OAUTH_TOKEN\)=.*/\1=set/p' | tr '\n' ' ')
    fi
    a="$email$TAB$org$TAB$sub$TAB$env"
    [ "$a" = "$acct" ] || printf '@moss account %s\n' "$a"
    acct=$a
}
send() {
    sz=$(wc -c < "$1" 2>/dev/null) || return 0
    sz=$((sz + 0))
    k="$T/$(printf '%s' "$2" | tr '/' '_')"
    if [ "$3" = whole ]; then
        c=$(cksum < "$1")
        [ "$c" != "$(cat "$k" 2>/dev/null)" ] || return 0
        printf '@moss data 0 %s %s\n' "$sz" "$2"
        head -c "$sz" "$1"
        printf '%s' "$c" > "$k"
        return 0
    fi
    o=-1
    [ ! -f "$k" ] || read -r o < "$k"
    if [ "$o" -lt 0 ]; then
        o=0
        [ "$sz" -le 16777216 ] || o=$((sz - 16777216))
    fi
    [ "$sz" -ge "$o" ] || o=0
    [ "$sz" -gt "$o" ] || { echo "$o" > "$k"; return 0; }
    printf '@moss data %s %s %s\n' "$o" "$((sz - o))" "$2"
    tail -c +"$((o + 1))" "$1" | head -c "$((sz - o))"
    echo "$sz" > "$k"
}
while :; do
    if [ -n "$MOSS_FAKE_FIND" ]; then find_claude
    elif [ -n "$pid" ] && [ ! -d "/proc/$pid" ]; then find_claude
    elif [ -z "$pid" ] && [ $((n % 4)) = 0 ]; then find_claude
    fi
    n=$((n + 1))
    if [ -z "$pid" ]; then
        [ -z "$said" ] || printf '@moss noclaude\n'
        said=; acct=
        printf '@moss tick\n'
        sleep 0.5
        continue
    fi
    session
    rel="projects/$m/$s.jsonl"
    now="$cfg$TAB$cwd$TAB$s$TAB$rel"
    if [ "$now" != "$said" ]; then printf '@moss claude %s\n' "$now"; said=$now; acct=; fi
    [ $((n % 10)) != 1 ] && [ -n "$acct" ] || account
    if [ -n "$s" ]; then
        send "$cfg/$rel" "$rel" tail
        for f in "$cfg/projects/$m/$s/subagents/"*; do
            [ -f "$f" ] || continue
            case "$f" in *.meta.json) w=whole ;; *) w=tail ;; esac
            send "$f" "projects/$m/$s/subagents/${f##*/}" "$w"
        done
    fi
    printf '@moss tick\n'
    sleep 0.5
done
)SH";

// One tab's link: the ssh it runs (by pid) and what the remote claude is, as last heard.
struct remote_link
{
    DWORD SshPid;            // the tab's ssh.exe
    std::wstring Command;    // the ssh this link runs (the tab's options, BatchMode, `sh -s <port>`)
    std::string Host;        // user@host as the tab's ssh names it
    std::wstring Root;       // its mirror: %TEMP%\moss-remote<instance>\<host>-<ssh pid>, deleted with the link
    HANDLE Job;
    HANDLE Thread;
    HANDLE Child;            // the link's ssh (closed by the thread when it ends)
    volatile LONG Stop;      // the tab's ssh is gone: the link's is ended, then the thread
    volatile LONG Ended;     // the thread is done (the main loop deletes it then)
    u64 EndedAtMs;
    CRITICAL_SECTION Lock;
    // under Lock:
    bool32 Found;            // a claude runs there
    std::string SessionId, Cwd; // its session and its folder there
    std::string Mirror;      // the local mirror of its config folder
    std::string Account;     // ClaudeAccount of the mirror
};

// "user@host:22" -> a folder name: letters, digits and . - _ @ kept, the rest '-'.
static std::wstring RemoteFolderName(const std::string& S)
{
    std::wstring Out;
    for(char C : S) { Out += (wchar_t)(isalnum((u8)C) || strchr(".-_@", C) ? C : '-'); }
    return Out.empty() ? L"-" : Out;
}

static DWORD WINAPI RemoteLinkThread(void* Param)
{
    Debug_NameThread("remote link");
    remote_link* L = (remote_link*)Param;
    SECURITY_ATTRIBUTES Inherit = {sizeof(Inherit), 0, TRUE};
    HANDLE InRead = 0, InWrite = 0, OutRead = 0, OutWrite = 0;
    HANDLE Null = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &Inherit, OPEN_EXISTING, 0, 0);
    CreatePipe(&InRead, &InWrite, &Inherit, 0);
    CreatePipe(&OutRead, &OutWrite, &Inherit, 1 << 16);
    SetHandleInformation(InWrite, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(OutRead, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW Si = {sizeof(Si)};
    Si.dwFlags = STARTF_USESTDHANDLES;
    Si.hStdInput = InRead;
    Si.hStdOutput = OutWrite;
    Si.hStdError = Null;
    PROCESS_INFORMATION Pi = {};
    std::wstring Line = L->Command; // CreateProcessW may write into it
    bool32 Started = CreateProcessW(0, &Line[0], 0, 0, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, 0, 0, &Si, &Pi);
    CloseHandle(InRead);
    CloseHandle(OutWrite);
    CloseHandle(Null);
    if(!Started)
    {
        Logf("remote", "%s: can't start ssh (%lu)", L->Host.c_str(), GetLastError());
        CloseHandle(InWrite);
        CloseHandle(OutRead);
        InterlockedExchange(&L->Ended, 1);
        return 0;
    }
    AssignProcessToJobObject(L->Job, Pi.hProcess);   // goes with the server
    ResumeThread(Pi.hThread);
    CloseHandle(Pi.hThread);
    L->Child = Pi.hProcess;
    if(L->Stop) { TerminateProcess(Pi.hProcess, 0); }
    Logf("remote", "%s: link started (ssh pid %lu)", L->Host.c_str(), Pi.dwProcessId);
    // the script, without the source's carriage returns; then its stdin closes (it reads nothing more)
    std::string Script;
    for(const char* C = g_RemoteScript; *C; ++C) { if(*C != '\r') { Script += *C; } }
    DWORD Wrote = 0;
    WriteFile(InWrite, Script.data(), (DWORD)Script.size(), &Wrote, 0);
    CloseHandle(InWrite);

    // --- what it says: lines, a data line's bytes after it ---
    std::string Buf, Mirror, SessionId, Cwd, Rel;
    std::wstring Env;
    std::set<std::string> Opened;   // files written since the link started: the first write starts the file again
    u64 Want = 0;                   // bytes of data still to come for File, at Offset
    std::wstring File;
    u64 Offset = 0;
    bool32 Changed = false, Heard = false, HeardAccount = false;   // published once its account is known too
    u64 AccountAtMs = 0;
    char Chunk[1 << 16];
    for(;;)
    {
        DWORD Got = 0;
        if(!ReadFile(OutRead, Chunk, sizeof(Chunk), &Got, 0) || !Got) { break; }
        Buf.append(Chunk, Got);
        size_t At = 0;
        for(;;)
        {
            if(Want)
            {
                // --- a data line's bytes, written into the mirror where they go ---
                u64 Take = (u64)(Buf.size() - At) < Want ? (u64)(Buf.size() - At) : Want;
                if(!Take) { break; }
                if(!File.empty())
                {
                    HANDLE H = CreateFileW(File.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_ALWAYS, 0, 0);
                    if(H != INVALID_HANDLE_VALUE)
                    {
                        LARGE_INTEGER Pos = {};
                        Pos.QuadPart = (LONGLONG)Offset;
                        SetFilePointerEx(H, Pos, 0, FILE_BEGIN);
                        DWORD Done = 0;
                        WriteFile(H, Buf.data() + At, (DWORD)Take, &Done, 0);
                        CloseHandle(H);
                    }
                }
                Offset += Take;
                Want -= Take;
                At += (size_t)Take;
                Changed = true;
                continue;
            }
            size_t End = Buf.find('\n', At);
            if(End == std::string::npos) { break; }
            std::string Msg = Buf.substr(At, End - At);
            At = End + 1;
            if(Msg.compare(0, 6, "@moss ") != 0) { continue; }   // a login banner or the like
            Msg = Msg.substr(6);
            size_t Space = Msg.find(' ');
            std::string Kind = Msg.substr(0, Space);
            std::string Rest = Space == std::string::npos ? std::string() : Msg.substr(Space + 1);
            std::vector<std::string> F;   // Rest's fields, tabs between
            for(size_t P = 0, S = 0; P <= Rest.size(); ++P)
            {
                if(P == Rest.size() || Rest[P] == '\t') { F.push_back(Rest.substr(S, P - S)); S = P + 1; }
            }
            if(!Heard) { Heard = true; Logf("remote", "%s: connected", L->Host.c_str()); }
            if(Kind == "claude" && F.size() >= 4)
            {
                // its config folder there names the mirror's folder here
                std::wstring Dir = L->Root + L"\\" + RemoteFolderName(F[0]);
                SHCreateDirectoryExW(0, Dir.c_str(), 0);
                Mirror = WideToUtf8(Dir);
                Cwd = F[1];
                SessionId = F[2];
                HeardAccount = false;   // the script sends it again after each "claude"
                Logf("remote", "%s: claude in %s, session %s", L->Host.c_str(), Cwd.c_str(), SessionId.c_str());
                Changed = true;
                AccountAtMs = 0;
            }
            else if(Kind == "noclaude")
            {
                Logf("remote", "%s: no claude", L->Host.c_str());
                SessionId.clear();
                EnterCriticalSection(&L->Lock);
                L->Found = false;
                LeaveCriticalSection(&L->Lock);
            }
            else if(Kind == "account" && F.size() >= 4 && !Mirror.empty())
            {
                // --- the account's fields, as the files ClaudeAccount reads: nothing else is in them ---
                std::string Global = "{\"oauthAccount\":{\"emailAddress\":\"" + F[0] + "\",\"organizationName\":\"" + F[1] + "\"}}";
                if(F[0].empty()) { Global = "{}"; }
                std::string Credentials = F[2].empty() ? std::string("{}") : "{\"subscriptionType\":\"" + F[2] + "\"}";
                for(int K = 0; K < 2; ++K)
                {
                    std::wstring Path = Utf8ToWide(Mirror) + (K ? L"\\.credentials.json" : L"\\.claude.json");
                    const std::string& Text = K ? Credentials : Global;
                    HANDLE H = CreateFileW(Path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
                    DWORD Done = 0;
                    if(H != INVALID_HANDLE_VALUE) { WriteFile(H, Text.data(), (DWORD)Text.size(), &Done, 0); CloseHandle(H); }
                }
                Env.clear();
                for(size_t P = 0; P < F[3].size();)
                {
                    size_t E = F[3].find(' ', P);
                    if(E == std::string::npos) { E = F[3].size(); }
                    if(E > P) { Env += Utf8ToWide(F[3].substr(P, E - P)); Env += L'\0'; }
                    P = E + 1;
                }
                Changed = true;
                HeardAccount = true;
                AccountAtMs = 0;
            }
            else if(Kind == "data")
            {
                // "data <offset> <length> <file>": a file under the config folder's projects, nothing else
                unsigned long long O = 0, N = 0;
                char Name[1024] = {};
                File.clear();
                if(sscanf_s(Rest.c_str(), "%llu %llu %1023[^\n]", &O, &N, Name, (unsigned)sizeof(Name)) == 3)
                {
                    std::string R = Name;
                    bool32 Safe = !Mirror.empty() && R.compare(0, 9, "projects/") == 0 && R.find("..") == std::string::npos &&
                                  R.find_first_of(":\\") == std::string::npos;
                    if(Safe)
                    {
                        std::wstring Path = Utf8ToWide(Mirror) + L"\\" + Utf8ToWide(R);
                        for(wchar_t& C : Path) { if(C == L'/') { C = L'\\'; } }
                        SHCreateDirectoryExW(0, Path.substr(0, Path.find_last_of(L'\\')).c_str(), 0);
                        // a file starts again at its first write since the link started, or when it's sent from 0
                        if(O == 0 || !Opened.count(R))
                        {
                            HANDLE H = CreateFileW(Path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, CREATE_ALWAYS, 0, 0);
                            if(H != INVALID_HANDLE_VALUE) { CloseHandle(H); }
                            Opened.insert(R);
                        }
                        File = Path;
                    }
                }
                Offset = O;
                Want = N;
            }
        }
        Buf.erase(0, At);
        // --- the account line again, once a second at most while things change ---
        u64 NowMs = GetTickCount64();
        if(Changed && !Want && HeardAccount && !SessionId.empty() && NowMs - AccountAtMs >= 1000)
        {
            std::string Account = ClaudeAccount(0, SessionId, Cwd, Utf8ToWide(Mirror), Env);
            EnterCriticalSection(&L->Lock);
            L->Found = true;
            L->SessionId = SessionId;
            L->Cwd = Cwd;
            L->Mirror = Mirror;
            if(!Account.empty()) { L->Account = Account; }
            LeaveCriticalSection(&L->Lock);
            Changed = false;
            AccountAtMs = NowMs;
        }
        if(L->Stop) { break; }
    }
    DWORD Code = 0;
    TerminateProcess(Pi.hProcess, 0);
    WaitForSingleObject(Pi.hProcess, 2000);
    GetExitCodeProcess(Pi.hProcess, &Code);
    Logf("remote", "%s: link ended (%s, exit %lu)", L->Host.c_str(), Heard ? "was connected" : "never connected", Code);
    CloseHandle(OutRead);
    EnterCriticalSection(&L->Lock);
    L->Found = false;
    LeaveCriticalSection(&L->Lock);
    InterlockedExchange(&L->Ended, 1);
    return 0;
}

// The tab's ssh command line taken apart: the destination, and the options a second connection needs as they are
// (config, identity, jump host, login, port, -o options, address family). Forwards, a remote command, tty and
// verbosity flags are left out. False when it names no destination.
static bool32 ParseSshLine(const std::wstring& Line, std::string& Host, std::wstring& Options)
{
    int Argc = 0;
    wchar_t** Argv = CommandLineToArgvW(Line.c_str(), &Argc);
    if(!Argv) { return false; }
    Host.clear();
    Options.clear();
    std::string Port;
    for(int I = 1; I < Argc && Host.empty(); ++I)
    {
        std::wstring A = Argv[I];
        if(A.size() < 2 || A[0] != L'-') { Host = WideToUtf8(A); continue; }
        // a run of flags ("-tt", "-4A"), the last of which may take a value (here or the next argument)
        for(size_t K = 1; K < A.size(); ++K)
        {
            wchar_t C = A[K];
            if(wcschr(L"BbcDEeFIiJLlmOoPpQRSWw", C))
            {
                std::wstring Value = K + 1 < A.size() ? A.substr(K + 1) : (I + 1 < Argc ? std::wstring(Argv[++I]) : std::wstring());
                if(wcschr(L"FiJlop", C)) { Options += std::wstring(L" -") + C + L" \"" + Value + L"\""; }
                if(C == L'p') { Port = WideToUtf8(Value); }
                break;
            }
            if(C == L'4' || C == L'6') { Options += std::wstring(L" -") + C; }
        }
    }
    LocalFree(Argv);
    if(!Host.empty() && !Port.empty()) { Host += ":" + Port; }
    return !Host.empty();
}

// The local port of a process's first established TCP connection (an ssh's to its host); 0 = none.
#pragma comment(lib, "iphlpapi.lib")
static u32 ProcessTcpPort(DWORD Pid)
{
    ULONG Size = 0;
    GetExtendedTcpTable(0, &Size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
    std::vector<u8> Table(Size + 4096);
    Size = (ULONG)Table.size();
    if(GetExtendedTcpTable(Table.data(), &Size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_CONNECTIONS, 0) == NO_ERROR)
    {
        MIB_TCPTABLE_OWNER_PID* T = (MIB_TCPTABLE_OWNER_PID*)Table.data();
        for(DWORD I = 0; I < T->dwNumEntries; ++I)
        {
            if(T->table[I].dwOwningPid == Pid && T->table[I].dwState == MIB_TCP_STATE_ESTAB) { return ntohs((u16)T->table[I].dwLocalPort); }
        }
    }
    Size = 0;
    GetExtendedTcpTable(0, &Size, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
    Table.assign(Size + 4096, 0);
    Size = (ULONG)Table.size();
    if(GetExtendedTcpTable(Table.data(), &Size, FALSE, AF_INET6, TCP_TABLE_OWNER_PID_CONNECTIONS, 0) == NO_ERROR)
    {
        MIB_TCP6TABLE_OWNER_PID* T = (MIB_TCP6TABLE_OWNER_PID*)Table.data();
        for(DWORD I = 0; I < T->dwNumEntries; ++I)
        {
            if(T->table[I].dwOwningPid == Pid && T->table[I].dwState == MIB_TCP_STATE_ESTAB) { return ntohs((u16)T->table[I].dwLocalPort); }
        }
    }
    return 0;
}

// A folder and everything in it, gone (no dialogs).
static void DeleteTree(const std::wstring& Dir)
{
    std::wstring From = Dir + L'\0';   // a list of paths, each ending in a 0, then a 0
    SHFILEOPSTRUCTW Op = {};
    Op.wFunc = FO_DELETE;
    Op.pFrom = From.c_str();
    Op.fFlags = FOF_NO_UI;
    if(GetFileAttributesW(Dir.c_str()) != INVALID_FILE_ATTRIBUTES) { SHFileOperationW(&Op); }
}

// A link for the tab's ssh (its exe and command line), its thread started. MOSS_TEST_SSH stands in for the ssh: a
// command run with "-s <port>" (a local sh, MOSS_FAKE_FIND naming the "remote" claude).
static remote_link* StartRemoteLink(DWORD SshPid, const std::wstring& SshExe, const std::wstring& SshLine, HANDLE Job)
{
    std::string Host;
    std::wstring Options;
    if(!ParseSshLine(SshLine, Host, Options)) { return 0; }
    u32 Port = ProcessTcpPort(SshPid);
    remote_link* L = new remote_link();
    L->SshPid = SshPid;
    L->Host = Host;
    L->Job = Job;
    InitializeCriticalSection(&L->Lock);
    wchar_t Base[MAX_PATH] = {}, Test[1024] = {};
    GetTempPathW(MAX_PATH, Base);
    std::wstring All = std::wstring(Base) + L"moss-remote" + InstanceSuffix();
    static bool32 Cleared = false;   // a server's first link clears what an earlier one left (it crashed, was killed)
    if(!Cleared) { DeleteTree(All); Cleared = true; }
    L->Root = All + L"\\" + RemoteFolderName(Host) + L"-" + std::to_wstring(SshPid);
    if(GetEnvironmentVariableW(L"MOSS_TEST_SSH", Test, 1024)) { L->Command = std::wstring(Test) + L" -s " + std::to_wstring(Port); }
    else
    {
        std::wstring Dest = Utf8ToWide(Host.substr(0, Host.rfind(':') == std::string::npos || Host.find(']') != std::string::npos ? Host.size() : Host.rfind(':')));
        L->Command = L"\"" + SshExe + L"\" -T -o BatchMode=yes -o ConnectTimeout=15 -o ServerAliveInterval=30 -o ClearAllForwardings=yes "
                     L"-o LogLevel=ERROR" + Options + L" \"" + Dest + L"\" \"sh -s " + std::to_wstring(Port) + L"\"";
    }
    Logf("remote", "ssh pid %lu: link to %s, its local port %u", SshPid, Host.c_str(), Port);
    L->Thread = CreateThread(0, 0, RemoteLinkThread, L, 0, 0);
    return L;
}

// The tab's ssh is gone: the link's ssh ends, then its thread; deleted once it has (FreeRemoteLink).
static void StopRemoteLink(remote_link* L)
{
    InterlockedExchange(&L->Stop, 1);
    if(L->Child) { TerminateProcess(L->Child, 0); }
}

static bool32 FreeRemoteLink(remote_link* L)
{
    if(WaitForSingleObject(L->Thread, 0) != WAIT_OBJECT_0) { return false; }
    CloseHandle(L->Thread);
    if(L->Child) { CloseHandle(L->Child); }
    DeleteTree(L->Root);
    DeleteCriticalSection(&L->Lock);
    delete L;
    return true;
}
