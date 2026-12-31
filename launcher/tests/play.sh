#!/bin/zsh
# ./play LIST [again] [see GAME-LIST]
#   plays a list of what a player does. Each list is a player's first day; with "again" the last day goes on.
#   With "see" the game, when your list starts it, is played by a list of its own and keeps pictures of what it shows.
here=${0:A:h}
[[ -f ${1:-} ]] || { print "usage: ./play LIST [again] [see GAME-LIST]"; exit 2; }
list=${1:A}; day=$here/day; pictures=$here/pictures/${list:t:r}; shift
if [[ ${1:-} == again ]]; then shift; else rm -rf $here/day; fi
game=(--no-window --no-sound --fast --steps 300)
if [[ ${1:-} == see ]]; then
    [[ -f ${2:-} ]] || { print "there is no list ${2:-} for the game"; exit 2; }
    mkdir -p $pictures/game
    game=(--fast --fixed-clock --setting look clean --events ${2:A} --pictures $pictures/game)
fi
mkdir -p $day/desktop $pictures
HOME=$here/files $here/OpenOutbreak.app/Contents/MacOS/outbreak-launcher --events $list --data $day/data --desktop $day/desktop \
    --search $here/files --pictures $pictures -- $game
ended=$?
for picture in $pictures/game/*.ppm(N); do sips -s format png $picture --out ${picture:r}.png > /dev/null && rm $picture; done
exit $ended
