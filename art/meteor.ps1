$ErrorActionPreference='Stop'
Add-Type -Path (Join-Path $PSScriptRoot 'EmberMaterial.cs') -ReferencedAssemblies System.Drawing
[EmberMaterial]::Bake((Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\resources\xmas')).Path)
