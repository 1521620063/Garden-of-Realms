# OPEN 普通 AI 会战复核

2027-01-02 · [测试计划 Q03](../superpowers/plans/2026-12-26-testing-release.md#q03自动-ai-平衡与真人试玩) · [开局与通路](OPEN-Q02.md) · [输入矩阵](../Data/TestMatrix.csv)

## 样本和判定

使用 GOR-Verify 的 Win64 Development Editor 和普通 AI，每秒 20 步，最多 72,000 步。末步仍未决记为超时，无胜者。双人 10 对文明，每对 10 个种子，每个种子对换出生位。三、四、五席各 60、40、10 场，按文明循环换位。每对双人文明各胜 8 至 12 场、无超时才通过初筛。增补种子、原键复跑和真人试玩单独记录。

## 复现

在工程根目录加载测试环境，按 AGENTS.md 编译验证副本。下例使用未占用的输出目录。若分批采集，给每批独立的名称，用加号连接该批的完整键，例如 `OPEN_2_001.1+OPEN_2_005.1`。审计时在 `$reports` 中传入同一构建的全部报告目录，核实二进制和矩阵一致。不同构建的战报不得合计。

```powershell
. D:\dev\GOR-Tests\Use-GardenTestEnvironment.ps1
$saved = 'D:\dev\GOR-Verify\Saved'
$engine = 'D:\Epic Games\UE_5.9\Engine'
$run = 'OpenBaselineAll'
$build = 'UE59-OPEN-' + (Get-FileHash 'D:\dev\GOR-Verify\Binaries\Win64\UnrealEditor-GardenOfRealms.dll').Hash.Substring(0,8).ToLowerInvariant()
& "$engine\Binaries\Win64\UnrealEditor-Cmd.exe" $GardenTestProject `
  -ModelContextProtocolPort=8123 -unattended -nosplash -nosound -nop4 -NoLiveCoding -NullRHI `
  "-abslog=$saved\Logs\$run.log" "-ReportExportPath=$saved\$run" `
  '-ExecCmds=Automation RunTests GardenOfRealms.RealmBalance.Schedule' '-TestExit=Automation Test Queue Empty' `
  '-RealmBalanceRuns=all'
$reports = @("$saved\$run")
python -B -m unittest discover -s Docs/Verification -p 'Test*Balance.py' -v
python -B Docs/Verification/CheckBalance.py @reports --build $build --out "$env:TEMP\$run-Audit"
python -B Docs/Verification/ReviewOpenBalance.py @reports --seed 11 --out "$env:TEMP\$run-Review"
```

[战报审计](CheckBalance.py)检查结算、收支、生产、科技、伤亡、命中和席位。每场用 Run 关联 Games.csv 和 Seats.csv，按 Seat 查获胜控制席，按 Spawn 查出生位置。OPEN 没有潮路，相关计数必须为零。

[换位复核](ReviewOpenBalance.py)输出 ControllerMirrors.csv。A、B 按矩阵文明顺序，AB 表示 A 在出生位 0，BA 表示 B 在出生位 0。两场都分出胜负才记录同一文明连胜或同一出生位连胜。Controller 单独记录控制席是否连胜，Split 表示两席各胜一场。NoCoreHitA 和 NoCoreHitB 分别统计该文明在两场中没有命中敌方核心的场数。缺场、超时或平局时这些列保留为短横线。换位结果只能帮助定位异常，不能单独证明成因。

两种审计在基线不完整、出现超时或胜率异常时返回 1 并保留结果。复核脚本只在收到全部 310 场后输出需要增补的参数。每个异常组合只列一个键，UE 自动补齐同组各出生方向。另开批次用该参数替换 `-RealmBalanceRuns`，同时加 `-RealmBalanceTrace`。将相同的加号分隔键串作为 `CheckBalance.py --extra` 的参数，给增补结果指定新的报告和输出目录。原键复跑单独使用 `-RealmBalanceRuns` 与跟踪参数。
