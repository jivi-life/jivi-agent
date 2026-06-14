#!/usr/bin/env bash
# orchestrator 라우팅 측정 실행 래퍼.
#   ./run_test.sh          50개 균형 샘플 스모크 (변형당 50, JSON 저장 안 함)
#   ./run_test.sh full     전체 200개 측정 → results/full_<타임스탬프>.json 저장
#   ./run_test.sh report   측정 없이 현재 상태로 리포트만
# 전체 소요시간(wall)을 함께 출력한다.
# 리포트: 측정(full/smoke)은 reports/<모드>_<타임스탬프>.html 이력, report는 reports/_preview.html 덮어쓰기.
# 측정 결과 JSON(results/<모드>_<타임스탬프>.json)은 full에서만 저장된다.
#   smoke는 측정 결과를 메모리에서 바로 렌더하므로 JSON을 남기지 않는다(저장은 --report 재렌더용 캐시).
# reports/·results/ 는 .gitignore 대상. 커밋용 정본 routing_report.html 은 사람이 reports/ 에서 골라 복사한다.
set -euo pipefail
cd "$(dirname "$0")"

case "${1:-smoke}" in
  smoke)  ARGS="--limit 50" ;;
  full)   ARGS="" ;;
  report) ARGS="--report" ;;
  *)      ARGS="$*" ;;   # 그 외 인자는 그대로 전달 (예: --force)
esac

echo ">>> python3 run_routing_eval.py ${ARGS}"
time python3 run_routing_eval.py ${ARGS}
