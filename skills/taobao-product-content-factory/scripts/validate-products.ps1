[CmdletBinding()]
param(
    [string]$Root = '.'
)

$ErrorActionPreference = 'Stop'

try {
    [Console]::OutputEncoding = [System.Text.Encoding]::UTF8
    $OutputEncoding = [System.Text.Encoding]::UTF8
}
catch {
}

$script:ErrorCount = 0
$script:WarningCount = 0
$script:Report = New-Object System.Collections.Generic.List[string]

function Add-ValidationError([string]$Code, [string]$Message) {
    $script:ErrorCount++
    $script:Report.Add("[ERROR] $Code | $Message")
}

function Add-ValidationWarning([string]$Code, [string]$Message) {
    $script:WarningCount++
    $script:Report.Add("[WARN] $Code | $Message")
}

try {
    $rootPath = (Resolve-Path -LiteralPath $Root).Path
}
catch {
    Write-Output "ERROR ROOT_NOT_FOUND | $Root"
    exit 1
}

$productsDir = Join-Path $rootPath 'products'
if (-not (Test-Path -LiteralPath $productsDir)) {
    Write-Output "ERROR PRODUCTS_DIR_MISSING | $productsDir"
    exit 1
}

$bannedWords = @()
$bannedPath = Join-Path $rootPath 'knowledge\banned-words.txt'
if (Test-Path -LiteralPath $bannedPath) {
    $bannedWords = Get-Content -LiteralPath $bannedPath -Encoding UTF8 |
        ForEach-Object { $_.Trim() } |
        Where-Object { $_ -and -not $_.StartsWith('#') }
}
else {
    Add-ValidationWarning 'BANNED_WORDS_MISSING' 'knowledge\banned-words.txt not found; banned-word check skipped.'
}

$files = @(Get-ChildItem -LiteralPath $productsDir -Filter '*.md' -File | Where-Object { $_.Name -notlike '_*' })
if ($files.Count -eq 0) {
    Write-Output "WARN NO_PRODUCTS | No product cards found in $productsDir"
    exit 0
}

$seenSkus = @{}
$scannedOutputDirs = @{}
$requiredFields = @('sku', 'category', 'brand', 'model', 'cost', 'price', 'stock', 'target', 'keywords')
$numberStyles = [System.Globalization.NumberStyles]::Float
$culture = [System.Globalization.CultureInfo]::InvariantCulture

foreach ($file in $files) {
    $text = Get-Content -LiteralPath $file.FullName -Raw -Encoding UTF8
    $frontMatter = $null
    if ($text -match '(?s)\A---\s*\r?\n(.*?)\r?\n---') {
        $frontMatter = $Matches[1]
    }
    if (-not $frontMatter) {
        Add-ValidationError 'FRONTMATTER_MISSING' "$($file.Name): no YAML frontmatter."
        continue
    }

    $fields = @{}
    foreach ($line in ($frontMatter -split "\r?\n")) {
        if ($line -match '^([A-Za-z0-9_.\-]+):\s*(.*)$') {
            $key = $Matches[1]
            $value = $Matches[2].Trim()
            if (-not $fields.ContainsKey($key)) {
                $fields[$key] = $value
            }
        }
    }

    foreach ($key in $requiredFields) {
        if (-not $fields.ContainsKey($key) -or [string]::IsNullOrWhiteSpace($fields[$key])) {
            Add-ValidationError 'FIELD_MISSING' "$($file.Name): missing or empty '$key'."
        }
    }

    $sku = $fields['sku']
    if (-not [string]::IsNullOrWhiteSpace($sku)) {
        if ($seenSkus.ContainsKey($sku)) {
            Add-ValidationError 'SKU_DUPLICATE' "$($file.Name): duplicate sku '$sku' (also in $($seenSkus[$sku]))."
        }
        else {
            $seenSkus[$sku] = $file.Name
        }
    }

    $cost = 0.0
    $price = 0.0
    $hasCost = $false
    $hasPrice = $false

    if ($fields.ContainsKey('cost')) {
        if ([double]::TryParse($fields['cost'], $numberStyles, $culture, [ref]$cost)) {
            $hasCost = $true
        }
        else {
            Add-ValidationError 'COST_NOT_NUMBER' "$($file.Name): cost is not numeric: $($fields['cost'])"
        }
    }

    if ($fields.ContainsKey('price')) {
        if ([double]::TryParse($fields['price'], $numberStyles, $culture, [ref]$price)) {
            $hasPrice = $true
        }
        else {
            Add-ValidationError 'PRICE_NOT_NUMBER' "$($file.Name): price is not numeric: $($fields['price'])"
        }
    }

    if ($hasCost -and $hasPrice -and $price -lt $cost) {
        Add-ValidationError 'PRICE_BELOW_COST' "$($file.Name): price $price < cost $cost."
    }

    if ($fields.ContainsKey('promo_price') -and -not [string]::IsNullOrWhiteSpace($fields['promo_price'])) {
        $promo = 0.0
        if ([double]::TryParse($fields['promo_price'], $numberStyles, $culture, [ref]$promo)) {
            if ($hasCost -and $promo -lt $cost) {
                Add-ValidationError 'PROMO_BELOW_COST' "$($file.Name): promo_price $promo < cost $cost."
            }
        }
        else {
            Add-ValidationError 'PROMO_NOT_NUMBER' "$($file.Name): promo_price is not numeric: $($fields['promo_price'])"
        }
    }

    if ($fields.ContainsKey('stock')) {
        $stock = 0
        if (-not [int]::TryParse($fields['stock'], [ref]$stock) -or $stock -lt 0) {
            Add-ValidationError 'STOCK_INVALID' "$($file.Name): stock must be a non-negative integer: $($fields['stock'])"
        }
    }

    if ($frontMatter -notmatch '(?m)^verified_claims:\s*') {
        Add-ValidationWarning 'CLAIMS_MISSING' "$($file.Name): no verified_claims section."
    }

    if (-not [string]::IsNullOrWhiteSpace($sku)) {
        $assetDir = Join-Path (Join-Path $rootPath 'assets') $sku
        if (-not (Test-Path -LiteralPath $assetDir)) {
            Add-ValidationWarning 'ASSETS_MISSING' "$($file.Name): assets directory not found: assets\$sku"
        }
        else {
            $images = @(Get-ChildItem -LiteralPath $assetDir -File | Where-Object { $_.Extension -match '^\.(jpg|jpeg|png|webp)$' })
            if ($images.Count -eq 0) {
                Add-ValidationWarning 'IMAGES_MISSING' "$($file.Name): no jpg/jpeg/png/webp images in assets\$sku"
            }
        }

        $outputDir = Join-Path (Join-Path $rootPath 'output') $sku
        $titlesPath = Join-Path $outputDir 'titles.json'
        if (Test-Path -LiteralPath $titlesPath) {
            try {
                $titlesJson = Get-Content -LiteralPath $titlesPath -Raw -Encoding UTF8 | ConvertFrom-Json
                $titles = @()

                if ($null -ne $titlesJson.titles) {
                    foreach ($item in @($titlesJson.titles)) {
                        if ($item -is [string]) {
                            $titles += $item
                        }
                        elseif ($null -ne $item.title) {
                            $titles += [string]$item.title
                        }
                    }
                }
                elseif ($titlesJson -is [array]) {
                    foreach ($item in @($titlesJson)) {
                        if ($item -is [string]) {
                            $titles += $item
                        }
                        elseif ($null -ne $item.title) {
                            $titles += [string]$item.title
                        }
                    }
                }

                if ($titles.Count -eq 0) {
                    Add-ValidationWarning 'TITLES_EMPTY' "$($file.Name): titles.json has no titles."
                }

                $seenTitles = @{}
                foreach ($title in $titles) {
                    if ([string]::IsNullOrWhiteSpace($title)) {
                        Add-ValidationError 'TITLE_EMPTY' "$($file.Name): empty title in titles.json."
                        continue
                    }
                    if ($title.Length -gt 30) {
                        Add-ValidationError 'TITLE_TOO_LONG' "$($file.Name): $($title.Length) chars (max 30): $title"
                    }
                    if ($seenTitles.ContainsKey($title)) {
                        Add-ValidationWarning 'TITLE_DUPLICATE' "$($file.Name): duplicate title: $title"
                    }
                    else {
                        $seenTitles[$title] = $true
                    }
                    $titleHits = @()
                    foreach ($word in $bannedWords) {
                        if ($title.IndexOf($word, [System.StringComparison]::OrdinalIgnoreCase) -ge 0) {
                            $titleHits += $word
                        }
                    }
                    if ($titleHits.Count -gt 0) {
                        Add-ValidationWarning 'BANNED_WORD' "$($file.Name): title contains high-risk words [$($titleHits -join ', ')]: $title"
                    }
                }
            }
            catch {
                Add-ValidationError 'TITLES_JSON_INVALID' "$($file.Name): cannot parse titles.json: $($_.Exception.Message)"
            }
        }

        if ((Test-Path -LiteralPath $outputDir) -and -not $scannedOutputDirs.ContainsKey($outputDir)) {
            $scannedOutputDirs[$outputDir] = $true
            $textFiles = @(Get-ChildItem -LiteralPath $outputDir -File | Where-Object { $_.Extension -in @('.md', '.txt') })
            foreach ($textFile in $textFiles) {
                $content = Get-Content -LiteralPath $textFile.FullName -Raw -Encoding UTF8
                $fileHits = @()
                foreach ($word in $bannedWords) {
                    if ($content.IndexOf($word, [System.StringComparison]::OrdinalIgnoreCase) -ge 0) {
                        $fileHits += $word
                    }
                }
                if ($fileHits.Count -gt 0) {
                    Add-ValidationWarning 'BANNED_WORD' "$sku/$($textFile.Name): contains high-risk words [$($fileHits -join ', ')]"
                }
            }
        }
    }
}

Write-Output "=== Product card validation ==="
Write-Output "Root: $rootPath"
Write-Output "Products: $($files.Count)"
Write-Output "Errors: $script:ErrorCount"
Write-Output "Warnings: $script:WarningCount"
foreach ($line in $script:Report) {
    Write-Output $line
}

if ($script:ErrorCount -gt 0) {
    exit 1
}
exit 0
