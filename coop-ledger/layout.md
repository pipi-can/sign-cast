<!-- 真实需求写在下面。技能文档里的块是参考样例，不要照抄。块只能把 [VALID] 改成 false，不能删除。 -->

[INDEX]: 2
[VALID]: true
[AUTHOR]: cursor-agent
[TITLE]: 在 src 下建立三端空目录
[COMMENTS]:
  仓库里有 src/device、src/client、src/server 三个空目录，分别留给设备端、管理端、服务端写代码。
  克隆仓库后这三个目录仍然在。
  protocol、tools、docs 仍在仓库根目录，这次不建立。
  验收：克隆仓库后查看 src/ 和仓库根目录，src/device、src/client、src/server 三个目录存在，protocol、tools、docs 不存在。
  不做：不建立 protocol、tools、docs，不放三端源码。
