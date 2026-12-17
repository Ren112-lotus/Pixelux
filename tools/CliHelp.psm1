# PowerShell treats --help as positional in ./script.ps1 --help and as a
# switch in pwsh -File script.ps1 --help. Callers support both forms.
function Write-PixeluxHelp {
    param($Command, [string]$Summary, [bool]$Json)
    $parameters=foreach($item in $Command.Parameters.Values) {
        if($item.Name -in 'HelpText','HelpJson') {continue}
        $type=if($item.Name -eq 'Jobs'){'Int32'}else{$item.ParameterType.Name}
        [ordered]@{name='-'+$item.Name;type=$type}
    }
    $syntax=foreach($p in $parameters) {
        if($p.type -eq 'SwitchParameter') {"[$($p.name)]"} else {"[$($p.name) <$($p.type)>]"}
    }
    $usage="$($Command.Name) $($syntax -join ' ') [--help | --help-json]"
    if($Json) {
        [ordered]@{tool=$Command.Name;summary=$Summary;usage=$usage;options=@($parameters)} |
            ConvertTo-Json -Depth 4 -Compress
    } else {
        $Summary
        $usage
    }
}
Export-ModuleMember -Function Write-PixeluxHelp
