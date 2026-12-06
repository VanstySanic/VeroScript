' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Namespace Host
	Public Partial Class Counter
		Public Function Touch(ByRef input As Integer) As Integer
			input += 1
			Return Value + input
		End Function
	End Class
End Namespace
