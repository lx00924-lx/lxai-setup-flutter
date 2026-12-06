第三方许可文本（随安装包分发）
==============================

这个目录里的文件会被 tool\build-payload.ps1 复制到 payload\licenses\，
最终随安装包解压到安装目录的 licenses\ 下 —— 也就是用户机器上能看到。

为什么单独放这里：
  · 这些组件的许可要求"随二进制分发时附带许可与声明"；
  · 它们不属于 App 自己的许可（App 的 LICENSE / NOTICE 在仓库根，另行分发）；
  · 放在 payload 里而不是手工拷贝，是为了重新打 payload 时不会丢。

文件对应关系
--------------------------------------------------------------------------
WebView2-LICENSE.txt   Microsoft.Web.WebView2 SDK 1.0.4258.31 的许可正文
                       （BSD-3-Clause）。安装器静态链接了
                       WebView2LoaderStatic.lib，所以必须随包带。
WebView2-NOTICE.txt    同一个 SDK 包的第三方声明（微软提供的清单）。
                       两份都是从 native\third_party\ 里原样复制的，
                       升级 SDK 时要一起换。
Expat.txt              Expat XML 解析器（MIT）。Python 的 pyexpat.pyd 用的是
                       它，而 CPython 自带的 LICENSE.txt 里没有这段文本。
miniz.txt              miniz 3.1.2（MIT）。安装器用它读追加在 exe 尾部的
                       ZIP 素材段。

不在这个目录里、但同样随包分发的
--------------------------------------------------------------------------
payload\python\LICENSE.txt   CPython 3.13 的许可全文（含 PSF、libffi、
                             OpenSSL/Apache-2.0），由 Python 运行时自带，
                             不用手工维护。
payload\python\Lib\site-packages\websockets-*.dist-info\
                             websockets 的 BSD 许可，随包自带。
payload\NOTICE               本项目自己的署名与商标声明（来自主仓库 123）。

维护方式
--------------------------------------------------------------------------
改完这里 → 重新跑 tool\build-payload.ps1（会复制到 payload\licenses\）
        → 再跑 tool\build-installer.ps1（打包成单文件 exe）。
两个脚本都会在自检里确认 licenses\ 下的文件到位。
