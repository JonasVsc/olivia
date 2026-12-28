$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$true
$root="build/compare-$([guid]::NewGuid())"
New-Item -ItemType Directory $root/candidate | Out-Null
git archive -o "$root/base.zip" f468e8a
Expand-Archive "$root/base.zip" "$root/base"
Copy-Item CMakeLists.txt,src,cmake,examples,include $root/candidate -Recurse -Force
foreach($i in 1..5){
    $order=if($i%2){'base','candidate'}else{'candidate','base'}
    foreach($v in ($order+'editor')){
        $s=if($v -eq 'base'){"$root/base"}else{"$root/candidate"}
        $d="$root/$v$i"
        $extra=@()
        $targets=@('olivia')
        $edits=@('clean','unchanged','examples/minimal_game/game.c','src/graphics/graphics.h')
        if($v -eq 'editor'){
            $extra=@('-DOLIVIA_BUILD_EDITOR=ON')
            $targets=@('olivia_editor','olivia_module')
            $edits+='src/editor/main.c'
        }
        cmake -S $s -B $d -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=OFF @extra | Out-Null
        foreach($edit in $edits){
            if($edit.Contains('/')){(Get-Item "$s/$edit").LastWriteTime=Get-Date}
            $sw=[Diagnostics.Stopwatch]::StartNew()
            $log=cmake --build $d --parallel 8 --target @targets
            $sw.Stop()
            "$i $v $edit $([math]::Round($sw.Elapsed.TotalMilliseconds,1)) $(($log|Select-String 'Building C object').Count) $(($log|Select-String 'Generating triangle').Count) $(($log|Select-String 'Linking C').Count)" | Tee-Object -Append "$root/results.txt"
        }
    }
}
