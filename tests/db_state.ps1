$conn = New-Object System.Data.SqlClient.SqlConnection('Server=localhost\SQLEXPRESS;Database=BlGame01_RE;Integrated Security=true;')
$conn.Open()
try {
    $cmd = $conn.CreateCommand()
    $cmd.CommandText = "SELECT COUNT(*), CHECKSUM_AGG(BINARY_CHECKSUM(*)) FROM dbo.RaidDungeon"
    $r = $cmd.ExecuteReader()
    if ($r.Read()) { Write-Output "RaidDungeon count=$($r.GetInt32(0)) checksum=$($r.GetValue(1))" }
    $r.Close()
} finally { $conn.Close() }
